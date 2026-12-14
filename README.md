物联网期末项目：教室温湿度实时监测与上云系统
姓名：任柏安    学号：20250301079
平台：WS63（Hi3863）+ LiteOS + 华为云 IoTDA
日期：2026-12

============================================================
一、文件说明
============================================================
一页方案说明.docx      场景、接线、流程图、验收对照、分工

源码\                  项目源码（15 个文件，需放入 SDK 编译）
├─ iot_project.c       主程序：两个任务、MQTT 连接与上报
├─ key_led.c / .h      按键控灯模块（新增：红灯7 / 绿灯11 / 按键14）
├─ CMakeLists.txt      构建配置
├─ dht11.c / .h        备用的 DHT11 单总线驱动（本项目未使用，未加入编译）
├─ wifi\wifi_connect.c WiFi 连接（基于官方 sta_sample）
├─ cjson\cjson_demo.c  JSON 报文组装（服务 Terminal，属性 temp/hum）
└─ environment\
   ├─ aht20.c          AHT20 温湿度驱动
   ├─ aht20_test.c     采集 + OLED 显示（已改为有限重试）
   ├─ ssd1306.c        OLED 驱动
   └─ ssd1306_fonts.c  字库

SDK需要改的文件\
├─ peripheral_CMakeLists.txt   原文件：samples/peripheral/CMakeLists.txt
└─ peripheral_Kconfig.txt      原文件：samples/peripheral/Kconfig

   这两个文件必须在 SDK 里改过，否则 Kconfig 中看不到
   “Support IoT project Sample” 这个开关，工程无法参与编译。

============================================================
二、如何编译（共 5 步）
============================================================
第 1 步：放源码
   把「源码」整个目录复制到 SDK 的：
   <SDK>/src/application/samples/peripheral/iot_project

第 2 步：改两个 SDK 文件
   ① 用 SDK需要改的文件\peripheral_CMakeLists.txt
      覆盖  <SDK>/src/application/samples/peripheral/CMakeLists.txt
   ② 用 SDK需要改的文件\peripheral_Kconfig.txt
      覆盖  <SDK>/src/application/samples/peripheral/Kconfig

   或者手工在两个文件里各加一段（见文件内搜索 IOT_PROJECT）：
   CMakeLists.txt 里加：
       if(DEFINED CONFIG_SAMPLE_SUPPORT_IOT_PROJECT)
           add_subdirectory_if_exist(iot_project)
       endif()
   Kconfig 里加：
       config SAMPLE_SUPPORT_IOT_PROJECT
           bool
           prompt "Support IoT project Sample (AHT20 + OLED + Key/LED + MQTT)."
           default n
           depends on ENABLE_PERIPHERAL_SAMPLE

第 3 步：打开工程
   用 VS Code + HiSpark Studio 打开 SDK 的 src 目录（芯片选 WS63）

第 4 步：勾选 Kconfig
   Application -> Enable Sample
   -> Enable the Sample of peripheral
   -> 勾选 Support IoT project Sample
   （不要勾选 Support hello world oled Sample）

第 5 步：编译与烧录
   点 rebuild，看到 SUCCESS 即编译成功
   点 Flash Project 烧录，出现 "Please reset the device" 时按板子 RST

============================================================
三、关键参数（在 iot_project.c 开头）
============================================================
CONFIG_WIFI_SSID    WiFi 名称（必须 2.4GHz）
CONFIG_WIFI_PWD     WiFi 密码
IOTDA_ADDRESS       华为云 MQTT 接入地址，格式 tcp://域名
DEVICE_ID           设备 ID（同时作为用户名）
DEVICE_SECRET       设备密钥（仅用于生成密码）
AUTH_TIMESTAMP      时间戳 YYYYMMDDHH
MQTT_PASSWORD       HMAC-SHA256(时间戳, 设备密钥) 的结果
CLIENT_ID           设备ID_0_0_时间戳
REPORT_INTERVAL_MS  上报周期，5000 毫秒

【重要】华为云的 MQTT 密码不是明文设备密钥，而是：
       密码 = HMACSHA256( key = 时间戳 , msg = 设备密钥 )
       且三处时间戳必须完全一致（AUTH_TIMESTAMP、CLIENT_ID 末尾、算密码用的）
       否则连接返回 0x04（用户名或密码错误）。

============================================================
四、三件事与验证方法
============================================================
① 读得到、看得见：OLED 显示温湿度，手捂传感器 5 秒内数值变化
② 按一下、灯就变：按 S1，红灯绿灯交替，再按变回
③ 传上去、看得见：云端物模型 temp / hum 每 5 秒刷新，与屏幕一致

硬件说明：底板只有一个扩展位，环境监测板（AHT20）与三色灯板（SSL）
不能同时插入，演示时分两段进行：
   第一段 插环境板，演示温湿度显示与云端上报
   第二段 断电换三色灯板，演示按键控制红绿灯

============================================================
五、我改动的六处代码（答辩说明）
============================================================
1. cjson/cjson_demo.c   服务 ID 改 Terminal，属性名改 temp / hum，
                        输出改 cJSON_PrintUnformatted
2. iot_project.c        上报周期 1000ms 改 5000ms
3. iot_project.c        新增 AUTH_TIMESTAMP 与 MQTT_PASSWORD，
                        conn_opts.password 用 HMAC 结果而非明文密钥
4. key_led.c（新增）    按键中断 + 红绿灯控制，共 66 行
5. environment/aht20_test.c  传感器初始化由死循环改为最多重试 20 次
6. iot_project.c        初始化顺序调整：先 key_led_init，后 aht20_init
============================================================
六、关于源码中的参数
============================================================
本压缩包中的源码已做脱敏处理：WiFi 名称密码、华为云设备 ID、设备密钥、
MQTT 密码、ClientID 均已替换为中文占位符。
如需实际运行，请填入自己的 WiFi 与华为云设备三元组，并按 README 第三节
重新计算 MQTT 密码。
