/**
 * DHT11 温湿度传感器驱动（单总线）
 * 平台：WS63 (HiHope NearLink DK3863E_V03)
 *
 * 接线：VCC -> 3V3    GND -> GND    DATA -> DHT11_GPIO
 */
#ifndef DHT11_H
#define DHT11_H

/**
 * @brief  初始化 DHT11（配置 GPIO、systick 延时）
 * @return 0 成功
 */
int dht11_init(void);

/**
 * @brief  读一次温湿度
 * @param  temp 温度（摄氏度，整数部分）
 * @param  humi 湿度（百分比，整数部分）
 * @return 0 成功，-1 失败（无响应/校验错/超时）
 */
int dht11_read(float *temp, float *humi);

#endif /* DHT11_H */
