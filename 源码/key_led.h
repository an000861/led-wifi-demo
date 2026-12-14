/**
 * 按键控制 LED（WS63 / HiHope NearLink DK3863E_V03 板）
 * 红灯 GPIO7、绿灯 GPIO11、按键 GPIO14（下降沿中断）
 */
#ifndef KEY_LED_H
#define KEY_LED_H

void key_led_init(void);
void key_led_update(void);
int key_led_get_state(void);

#endif /* KEY_LED_H */
