/**
 * 按键控制 LED 实现
 * 按一次：灯变（红亮绿灭）；再按一次：变回去（绿亮红灭）
 */
#include "pinctrl.h"
#include "gpio.h"
#include "hal_gpio.h"
#include "soc_osal.h"
#include "common_def.h"
#include "key_led.h"

#define LED_RED_GPIO    7      /* 红灯 */
#define LED_GREEN_GPIO  11     /* 绿灯 */
#define BUTTON_GPIO     14     /* 按键 */

static volatile int g_ledState = 0;   /* 0=绿亮 1=红亮 */

/* 按键中断回调：翻转状态 */
static void gpio_callback_func(pin_t pin, uintptr_t param)
{
    UNUSED(pin);
    UNUSED(param);

    g_ledState = !g_ledState;
    osal_printk("[KEY] pressed, led state = %d\r\n", g_ledState);
}

void key_led_init(void)
{
    /* 红灯：输出，默认灭 */
    uapi_pin_set_mode(LED_RED_GPIO, HAL_PIO_FUNC_GPIO);
    uapi_gpio_set_dir(LED_RED_GPIO, GPIO_DIRECTION_OUTPUT);
    uapi_gpio_set_val(LED_RED_GPIO, GPIO_LEVEL_LOW);

    /* 绿灯：输出，默认亮 */
    uapi_pin_set_mode(LED_GREEN_GPIO, HAL_PIO_FUNC_GPIO);
    uapi_gpio_set_dir(LED_GREEN_GPIO, GPIO_DIRECTION_OUTPUT);
    uapi_gpio_set_val(LED_GREEN_GPIO, GPIO_LEVEL_HIGH);

    /* 按键：输入 + 下降沿中断 */
    uapi_pin_set_mode(BUTTON_GPIO, HAL_PIO_FUNC_GPIO);
    gpio_select_core(BUTTON_GPIO, CORES_APPS_CORE);
    uapi_gpio_set_dir(BUTTON_GPIO, GPIO_DIRECTION_INPUT);

    if (uapi_gpio_register_isr_func(BUTTON_GPIO, GPIO_INTERRUPT_FALLING_EDGE,
                                   gpio_callback_func) != 0) {
        osal_printk("[KEY] register isr failed\r\n");
        uapi_gpio_unregister_isr_func(BUTTON_GPIO);
    }
}

/* 主循环里周期调用，让灯跟随状态（中断里不做 GPIO 操作更安全） */
void key_led_update(void)
{
    if (g_ledState) {
        uapi_gpio_set_val(LED_RED_GPIO, GPIO_LEVEL_HIGH);
        uapi_gpio_set_val(LED_GREEN_GPIO, GPIO_LEVEL_LOW);
    } else {
        uapi_gpio_set_val(LED_RED_GPIO, GPIO_LEVEL_LOW);
        uapi_gpio_set_val(LED_GREEN_GPIO, GPIO_LEVEL_HIGH);
    }
}

int key_led_get_state(void)
{
    return g_ledState;
}
