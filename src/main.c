/*
 * nRF54L15-DK External LED Control with PWM
 * Button 0: LED on
 * Button 1: LED blink
 * Button 2: LED fade (hardware PWM)
 * Button 3: LED off
 * 
 * Based on nRF54L15DK device tree information:
 * - PWM20 is available and configured
 * - pwm-led0 alias points to pwm_led1 which uses PWM20
 * - Only P1 domain supports both PWM and GPIO
 * 
 * External LED connections:
 * LED1: P1.10 (same as board LED1, supports PWM) - for fade effect
 * LED2: P1.11 or any available P1 pin - for additional control
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/sys/printk.h>

/* Use the existing PWM LED configuration from device tree */
static const struct pwm_dt_spec pwm_led1 = PWM_DT_SPEC_GET(DT_ALIAS(pwm_led0));

/* Additional PWM LED - using PWM20 channel 1 for second LED */
static const struct pwm_dt_spec pwm_led2 = {
    .dev = DEVICE_DT_GET(DT_NODELABEL(pwm20)),
    .channel = 1,
    .period = PWM_MSEC(20),
    .flags = PWM_POLARITY_NORMAL
};

/* Button definitions from device tree */
#define SW0_NODE	DT_ALIAS(sw0)
#define SW1_NODE	DT_ALIAS(sw1) 
#define SW2_NODE	DT_ALIAS(sw2)
#define SW3_NODE	DT_ALIAS(sw3)

static const struct gpio_dt_spec button0 = GPIO_DT_SPEC_GET_OR(SW0_NODE, gpios, {0});
static const struct gpio_dt_spec button1 = GPIO_DT_SPEC_GET_OR(SW1_NODE, gpios, {0});
static const struct gpio_dt_spec button2 = GPIO_DT_SPEC_GET_OR(SW2_NODE, gpios, {0});
static const struct gpio_dt_spec button3 = GPIO_DT_SPEC_GET_OR(SW3_NODE, gpios, {0});

static struct gpio_callback button0_cb_data;
static struct gpio_callback button1_cb_data;
static struct gpio_callback button2_cb_data;
static struct gpio_callback button3_cb_data;

/* Configuration constants */
#define FADE_STEPS          100U    // Number of steps in fade cycle
#define FADE_INTERVAL_MS    20U     // Fade update interval in ms
#define BLINK_INTERVAL_MS   500U    // Blink interval in ms
#define IDLE_INTERVAL_MS    100U    // Idle mode update interval

/* LED mode definitions */
typedef enum {
    LED_OFF,
    LED_ON,
    LED_BLINK,
    LED_FADE
} led_mode_t;

static volatile led_mode_t current_mode = LED_OFF;
static struct k_thread led_thread;
static K_THREAD_STACK_DEFINE(led_stack, 1024);

/* Button interrupt handlers */
void button0_pressed(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    current_mode = LED_ON;
    printk("Button 0 pressed - LEDs ON\n");
}

void button1_pressed(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    current_mode = LED_BLINK;
    printk("Button 1 pressed - LEDs ALTERNATING BLINK\n");
}

void button2_pressed(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    current_mode = LED_FADE;
    printk("Button 2 pressed - LEDs ALTERNATING FADE (Breathing Wave)\n");
}

void button3_pressed(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    current_mode = LED_OFF;
    printk("Button 3 pressed - LEDs OFF\n");
}

/* LED control thread */
void led_control_thread(void *arg1, void *arg2, void *arg3)
{
    uint32_t pulse_width1 = 0U;
    uint32_t pulse_width2 = 0U;
    uint32_t step = pwm_led1.period / FADE_STEPS;  // Assume both LEDs have same period
    int8_t fade_dir1 = 1;   // Use signed int for cleaner logic
    int8_t fade_dir2 = -1;  // Opposite direction
    bool blink_state = false;
    bool fade_initialized = false;
    
    while (1) {
        switch (current_mode) {
            case LED_OFF:
                pwm_set_pulse_dt(&pwm_led1, 0);
                pwm_set_pulse_dt(&pwm_led2, 0);
                fade_initialized = false;
                k_msleep(IDLE_INTERVAL_MS);
                break;
                
            case LED_ON:
                pwm_set_pulse_dt(&pwm_led1, pwm_led1.period);
                pwm_set_pulse_dt(&pwm_led2, pwm_led2.period);
                fade_initialized = false;
                k_msleep(IDLE_INTERVAL_MS);
                break;
                
            case LED_BLINK:
                blink_state = !blink_state;
                pwm_set_pulse_dt(&pwm_led1, blink_state ? pwm_led1.period : 0);
                pwm_set_pulse_dt(&pwm_led2, blink_state ? 0 : pwm_led2.period);
                fade_initialized = false;
                k_msleep(BLINK_INTERVAL_MS);
                break;
                
            case LED_FADE:
                // Initialize fade cycle only once
                if (!fade_initialized) {
                    pulse_width1 = 0U;
                    pulse_width2 = pwm_led2.period;
                    fade_dir1 = 1;
                    fade_dir2 = -1;
                    fade_initialized = true;
                }
                
                // Update both LEDs
                pwm_set_pulse_dt(&pwm_led1, pulse_width1);
                pwm_set_pulse_dt(&pwm_led2, pulse_width2);
                
                // Update LED1
                pulse_width1 += (fade_dir1 * step);
                if (pulse_width1 >= pwm_led1.period) {
                    pulse_width1 = pwm_led1.period;
                    fade_dir1 = -1;
                } else if ((int32_t)pulse_width1 <= 0) {
                    pulse_width1 = 0;
                    fade_dir1 = 1;
                }
                
                // Update LED2 (opposite)
                pulse_width2 += (fade_dir2 * step);
                if (pulse_width2 >= pwm_led2.period) {
                    pulse_width2 = pwm_led2.period;
                    fade_dir2 = -1;
                } else if ((int32_t)pulse_width2 <= 0) {
                    pulse_width2 = 0;
                    fade_dir2 = 1;
                }
                
                k_msleep(FADE_INTERVAL_MS);
                break;
        }
    }
}

int main(void)
{
    int ret;
    
    printk("nRF54L15-DK PWM LED Control Demo\n");
    printk("PWM LED1: Uses PWM20 Channel 0 (same pin as board LED1)\n");
    printk("PWM LED2: Uses PWM20 Channel 1 (P1.11)\n");
    printk("Button 0: LEDs ON\n");
    printk("Button 1: LEDs ALTERNATING BLINK\n");
    printk("Button 2: LEDs ALTERNATING FADE (Breathing Wave)\n");
    printk("Button 3: LEDs OFF\n");

    /* Check PWM devices */
    if (!pwm_is_ready_dt(&pwm_led1)) {
        printk("Error: PWM LED1 device %s is not ready\n", pwm_led1.dev->name);
        return 0;
    }
    
    if (!pwm_is_ready_dt(&pwm_led2)) {
        printk("Error: PWM LED2 device %s is not ready\n", pwm_led2.dev->name);
        return 0;
    }
    
    printk("PWM devices ready. LED1 Period: %u ns, LED2 Period: %u ns\n", 
           pwm_led1.period, pwm_led2.period);

    /* Configure buttons */
    if (!gpio_is_ready_dt(&button0) || !gpio_is_ready_dt(&button1) || 
        !gpio_is_ready_dt(&button2) || !gpio_is_ready_dt(&button3)) {
        printk("Error: Button device not ready\n");
        return 0;
    }

    ret = gpio_pin_configure_dt(&button0, GPIO_INPUT);
    ret += gpio_pin_configure_dt(&button1, GPIO_INPUT);
    ret += gpio_pin_configure_dt(&button2, GPIO_INPUT);
    ret += gpio_pin_configure_dt(&button3, GPIO_INPUT);
    if (ret < 0) {
        printk("Error: Failed to configure button pins\n");
        return 0;
    }

    /* Configure button interrupts */
    ret = gpio_pin_interrupt_configure_dt(&button0, GPIO_INT_EDGE_TO_ACTIVE);
    ret += gpio_pin_interrupt_configure_dt(&button1, GPIO_INT_EDGE_TO_ACTIVE);
    ret += gpio_pin_interrupt_configure_dt(&button2, GPIO_INT_EDGE_TO_ACTIVE);
    ret += gpio_pin_interrupt_configure_dt(&button3, GPIO_INT_EDGE_TO_ACTIVE);
    if (ret < 0) {
        printk("Error: Failed to configure button interrupts\n");
        return 0;
    }

    /* Initialize button callbacks */
    gpio_init_callback(&button0_cb_data, button0_pressed, BIT(button0.pin));
    gpio_init_callback(&button1_cb_data, button1_pressed, BIT(button1.pin));
    gpio_init_callback(&button2_cb_data, button2_pressed, BIT(button2.pin));
    gpio_init_callback(&button3_cb_data, button3_pressed, BIT(button3.pin));

    gpio_add_callback(button0.port, &button0_cb_data);
    gpio_add_callback(button1.port, &button1_cb_data);
    gpio_add_callback(button2.port, &button2_cb_data);
    gpio_add_callback(button3.port, &button3_cb_data);

    /* Initialize LEDs to off state */
    pwm_set_pulse_dt(&pwm_led1, 0);
    pwm_set_pulse_dt(&pwm_led2, 0);

    /* Start LED control thread */
    k_thread_create(&led_thread, led_stack, K_THREAD_STACK_SIZEOF(led_stack),
                    led_control_thread, NULL, NULL, NULL,
                    K_PRIO_PREEMPT(7), 0, K_NO_WAIT);

    printk("System initialized. Press buttons to control LEDs.\n");
    printk("Note: Both LEDs use PWM for smooth breathing effect\n");

    while (1) {
        k_msleep(1000);
    }

    return 0;
}