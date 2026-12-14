/**
 * 物联网期末项目：温湿度采集 + OLED 显示 + 按键控灯 + 华为云 IoTDA 上报
 * 平台：WS63（HiHope NearLink DK3863E_V03）
 * 硬件：核心板 + OLED 板 + EM 环境监测板(AHT20)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "MQTTClient.h"
#include "MQTTClientPersistence.h"
#include "osal_debug.h"
#include "los_memory.h"
#include "los_task.h"
#include "soc_osal.h"
#include "app_init.h"
#include "common_def.h"
#include "watchdog.h"

#include "wifi/wifi_connect.h"
#include "cjson/cjson_demo.h"
#include "environment/aht20_test.h"
#include "environment/aht20.h"
#include "key_led.h"

/* MQTT SDK 内部初始化函数，头文件里没有声明，需要自己 extern */
extern int MQTTClient_init(void);

/* ==================== ① WiFi（改成你自己的） ==================== */
#define CONFIG_WIFI_SSID    "你的WiFi名称"
#define CONFIG_WIFI_PWD     "你的WiFi密码"

/* ==================== ② 华为云 IoTDA（HMAC-SHA256 认证） ==================== */
#define IOTDA_ADDRESS       "tcp://b3481c7a1f.st1.iotda-device.cn-east-3.myhuaweicloud.com"
#define DEVICE_ID           "你的设备ID"

/* 设备密钥（注册设备时平台给出，用于生成下面的 MQTT 密码） */
#define DEVICE_SECRET       "你的设备密钥"

/* 时间戳：格式 YYYYMMDDHH，必须与 CLIENT_ID 末尾一致 */
#define AUTH_TIMESTAMP      "2026121322"

/* MQTT 密码 = HMACSHA256(key=时间戳, msg=设备密钥)，用脚本预先生成 */
#define MQTT_PASSWORD       "HMAC计算结果"

/* 客户端ID = 设备ID_0_0_时间戳 */
#define CLIENT_ID           "设备ID_0_0_时间戳"

/* ==================== ③ 上报间隔（任务书要求 5 秒） ==================== */
#define REPORT_INTERVAL_MS  5000

#define QOS                 1
#define TASK_PRIO           24
#define TASK_STACK_SIZE     0x1000
#define MSG_MAX_LEN         28
#define MSG_QUEUE_SIZE      32

typedef enum {
    EN_MSG_PARS = 1,
    EN_MSG_REPORT = 2,
} en_msg_type_t;

typedef struct {
    int msg_type;
    char temp[10];
    char humi[10];
    char *receive_payload;
} MQTT_msg;

static unsigned long g_msg_queue;
static MQTTClient g_client;

/* ==================== MQTT 回调 ==================== */
static void delivered(void *context, MQTTClient_deliveryToken dt)
{
    unused(context);
    unused(dt);
}

static int msgArrved(void *context, char *topic_name, int topic_len, MQTTClient_message *message)
{
    unused(context);
    unused(topic_len);
    unused(topic_name);
    unused(message);
    return 1;
}

static void connlost(void *context, char *cause)
{
    unused(context);
    printf("mqtt connection lost, cause: %s\r\n", cause);
}

/* ==================== MQTT 连接 ==================== */
static int mqtt_connect(void)
{
    MQTTClient_connectOptions conn_opts = MQTTClient_connectOptions_initializer;
    int rc;

    printf("start mqtt connect...\r\n");
    MQTTClient_init();
    MQTTClient_create(&g_client, IOTDA_ADDRESS, CLIENT_ID, MQTTCLIENT_PERSISTENCE_NONE, NULL);

    conn_opts.keepAliveInterval = 120;
    conn_opts.cleansession = 1;
    conn_opts.username = DEVICE_ID;
    conn_opts.password = MQTT_PASSWORD;   /* HMAC 计算出的密码，不是明文密钥 */

    MQTTClient_setCallbacks(g_client, NULL, connlost, msgArrved, delivered);

    rc = MQTTClient_connect(g_client, &conn_opts);
    if (rc != MQTTCLIENT_SUCCESS) {
        printf("Failed to connect, return code %d\r\n", rc);
        return -1;
    }
    printf("connect to IoTDA success\r\n");
    return 0;
}

/* ==================== 上报 ==================== */
static int mqtt_publish(const char *topic, MQTT_msg *report_msg)
{
    MQTTClient_message pubmsg = MQTTClient_message_initializer;
    MQTTClient_deliveryToken token;
    int rc;
    char *msg = make_json("Terminal", report_msg->temp, report_msg->humi);

    if (msg == NULL) {
        return -1;
    }

    pubmsg.payload = msg;
    pubmsg.payloadlen = (int)strlen(msg);
    pubmsg.qos = QOS;
    pubmsg.retained = 0;

    rc = MQTTClient_publishMessage(g_client, topic, &pubmsg, &token);
    if (rc != MQTTCLIENT_SUCCESS) {
        printf("mqtt publish failed, rc=%d\r\n", rc);
    } else {
        printf("report ok: %s\r\n", msg);
    }
    osal_kfree(msg);
    return rc;
}

/* ==================== MQTT 任务 ==================== */
static int mqtt_task(void)
{
    MQTT_msg *report_msg = osal_kmalloc(sizeof(MQTT_msg), 0);
    if (report_msg == NULL) {
        return -1;
    }
    uint32_t resize = sizeof(MQTT_msg);
    int ret;

    wifi_connect(CONFIG_WIFI_SSID, CONFIG_WIFI_PWD);

    ret = mqtt_connect();
    if (ret != 0) {
        printf("mqtt connect failed, result %d\r\n", ret);
    }
    osal_msleep(1000);

    char *report_topic = combine_strings(3, "$oc/devices/", DEVICE_ID, "/sys/properties/report");
    printf("report topic = %s\r\n", report_topic);

    while (1) {
        ret = osal_msg_queue_read_copy(g_msg_queue, report_msg, &resize, OSAL_WAIT_FOREVER);
        if (ret != 0) {
            continue;
        }
        if (report_msg->msg_type == EN_MSG_REPORT) {
            mqtt_publish(report_topic, report_msg);
        }
    }
    return 0;
}

/* ==================== 采集任务（AHT20 + OLED + 按键） ==================== */
static void environment_task(void)
{
    MQTT_msg *mqtt_msg = osal_kmalloc(sizeof(MQTT_msg), 0);
    environment_msg aht_msg;

    if (mqtt_msg == NULL) {
        return;
    }

    /* 先初始化按键和 LED，保证灯与按键一定能用 */
    key_led_init();
    /* 再初始化 I2C、OLED、AHT20（内部有重试上限，不会死等） */
    aht20_init();

    while (1) {
        key_led_update();

        aht20_test_task(&aht_msg);   /* 读数并刷新 OLED */

        if (aht_msg.temperature != 0 && aht_msg.humidity != 0) {
            sprintf(mqtt_msg->temp, "%.1f", aht_msg.temperature);
            sprintf(mqtt_msg->humi, "%.0f", aht_msg.humidity);
            mqtt_msg->msg_type = EN_MSG_REPORT;
            printf("temperature = %s, humidity = %s\r\n", mqtt_msg->temp, mqtt_msg->humi);
            osal_msg_queue_write_copy(g_msg_queue, mqtt_msg, sizeof(MQTT_msg), OSAL_WAIT_FOREVER);
        }

        osal_msleep(REPORT_INTERVAL_MS);
    }
}

/* ==================== 入口 ==================== */
static void iot_project_entry(void)
{
    uint32_t ret;

    uapi_watchdog_disable();

    ret = osal_msg_queue_create("iot_q", MSG_QUEUE_SIZE, &g_msg_queue, 0, MSG_MAX_LEN);
    if (ret != OSAL_SUCCESS) {
        printf("create queue failed, error: %x\r\n", ret);
        return;
    }

    osal_task *mqtt_handle = NULL;
    osal_task *env_handle = NULL;

    osal_kthread_lock();
    mqtt_handle = osal_kthread_create((osal_kthread_handler)mqtt_task, 0, "MqttTask", TASK_STACK_SIZE);
    if (mqtt_handle != NULL) {
        osal_kthread_set_priority(mqtt_handle, TASK_PRIO);
        osal_kfree(mqtt_handle);
    }
    env_handle = osal_kthread_create((osal_kthread_handler)environment_task, 0, "EnvTask", TASK_STACK_SIZE);
    if (env_handle != NULL) {
        osal_kthread_set_priority(env_handle, TASK_PRIO);
        osal_kfree(env_handle);
    }
    osal_kthread_unlock();
}

app_run(iot_project_entry);