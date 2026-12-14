/**
 * DHT11 温湿度传感器驱动实现（单总线）
 *
 * 时序（DHT11 数据手册）：
 *   主机拉低 >=18ms -> 释放总线
 *   DHT11 应答：80us 低 + 80us 高
 *   40 位数据：每 bit = 50us 低 + 高电平(26~28us = 0，70us = 1)
 *   数据格式：湿度整数 湿度小数 温度整数 温度小数 校验和
 */
#include "pinctrl.h"
#include "gpio.h"
#include "hal_gpio.h"
#include "systick.h"
#include "soc_osal.h"
#include "common_def.h"
#include "dht11.h"

/* ==================== 接线引脚（按实际情况改） ==================== */
/* 板子已占用：7/11/10 = LED，14 = 按键，15/16 = I2C(OLED)，9 = 蜂鸣器 PWM
 * 所以这里选 5，把 DHT11 的 DATA 接到底板 GPIO5 排针
 */
#define DHT11_GPIO          5

#define DHT11_TIMEOUT_US    120     /* 单个电平等待超时 */
#define DHT11_START_MS      20      /* 起始低电平 >=18ms */

/* ---------------- 底层引脚操作 ---------------- */
static inline void dht_pin_output(void)
{
    uapi_gpio_set_dir(DHT11_GPIO, GPIO_DIRECTION_OUTPUT);
}

static inline void dht_pin_input(void)
{
    uapi_gpio_set_dir(DHT11_GPIO, GPIO_DIRECTION_INPUT);
}

static inline void dht_pin_write(int high)
{
    uapi_gpio_set_val(DHT11_GPIO, high ? GPIO_LEVEL_HIGH : GPIO_LEVEL_LOW);
}

static inline int dht_pin_read(void)
{
    return (uapi_gpio_get_val(DHT11_GPIO) == GPIO_LEVEL_HIGH) ? 1 : 0;
}

/* ---------------- 等待电平变化（带超时） ---------------- */
static int dht_wait_level(int level, uint32_t timeout_us, uint32_t *cost_us)
{
    uint64_t start = uapi_systick_get_us();

    while (dht_pin_read() != level) {
        if ((uint32_t)(uapi_systick_get_us() - start) > timeout_us) {
            return -1;
        }
    }
    if (cost_us != NULL) {
        *cost_us = (uint32_t)(uapi_systick_get_us() - start);
    }
    return 0;
}

/* ---------------- 初始化 ---------------- */
int dht11_init(void)
{
    uapi_systick_init();

    uapi_pin_set_mode(DHT11_GPIO, HAL_PIO_FUNC_GPIO);
    uapi_pin_set_pull(DHT11_GPIO, PIN_PULL_TYPE_UP);
    dht_pin_output();
    dht_pin_write(1);

    osal_msleep(1000);      /* DHT11 上电后需要 1 秒稳定 */
    osal_printk("[DHT11] init on GPIO%d\r\n", DHT11_GPIO);
    return 0;
}

/* ---------------- 读取一次 ---------------- */
int dht11_read(float *temp, float *humi)
{
    uint8_t data[5] = {0};
    uint32_t high_us = 0;
    int i;

    if (temp == NULL || humi == NULL) {
        return -1;
    }

    /* ① 主机起始信号：拉低 20ms，然后释放 */
    dht_pin_output();
    dht_pin_write(0);
    uapi_systick_delay_ms(DHT11_START_MS);
    dht_pin_write(1);
    uapi_systick_delay_us(30);
    dht_pin_input();        /* 释放总线，靠上拉电阻拉高 */

    /* ② 等待 DHT11 应答：低 80us -> 高 80us -> 低 80us */
    if (dht_wait_level(0, DHT11_TIMEOUT_US, NULL) != 0) {
        return -1;          /* 没有响应，检查接线 */
    }
    if (dht_wait_level(1, DHT11_TIMEOUT_US, NULL) != 0) {
        return -1;
    }
    if (dht_wait_level(0, DHT11_TIMEOUT_US, NULL) != 0) {
        return -1;
    }

    /* ③ 读 40 位：每 bit 先 50us 低，再高电平（时长决定 0/1） */
    for (i = 0; i < 40; i++) {
        /* 等低电平结束，进入高电平 */
        if (dht_wait_level(1, DHT11_TIMEOUT_US, NULL) != 0) {
            return -1;
        }
        /* 测量高电平持续时间 */
        if (dht_wait_level(0, DHT11_TIMEOUT_US, &high_us) != 0) {
            return -1;
        }

        data[i / 8] <<= 1;
        if (high_us > 40) {          /* >40us 判为 1，否则为 0 */
            data[i / 8] |= 0x01;
        }
    }

    /* ④ 校验：前 4 字节之和的低 8 位 == 第 5 字节 */
    if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4]) {
        osal_printk("[DHT11] checksum error: %d %d %d %d %d\r\n",
                    data[0], data[1], data[2], data[3], data[4]);
        return -1;
    }

    /* ⑤ 解析：DHT11 小数位固定为 0 */
    *humi = (float)data[0] + (float)data[1] * 0.1f;
    *temp = (float)data[2] + (float)data[3] * 0.1f;

    return 0;
}
