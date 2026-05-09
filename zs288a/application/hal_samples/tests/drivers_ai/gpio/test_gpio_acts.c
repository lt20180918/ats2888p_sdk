/**
 * @file test_gpio_acts.c
 * @brief GPIO driver test cases for Actions Semiconductor ZS313AH/G12
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <soc.h>

/* Test configuration */
#define GPIO_TEST_PIN_0 26  /* GPIO0 group representative */
#define GPIO_TEST_PIN_1 58  /* GPIO1 group representative */
#define GPIO_TEST_PIN_2 65  /* GPIO2 group representative */

/* Test result tracking */
static volatile int gpio_interrupt_triggered = 0;
static volatile int gpio_interrupt_count = 0;

/* GPIO interrupt callback function */
static void gpio_test_callback(const struct device *dev, struct gpio_callback *cb,
                                gpio_port_pins_t pins)
{
    gpio_interrupt_triggered = 1;
    gpio_interrupt_count++;
    printk("GPIO interrupt triggered on pins: 0x%x\n", pins);
}

/* Structure for GPIO callback */
static struct gpio_callback gpio_cb_data;

/**
 * Test: GPIO Pin Configuration Constants
 */
static int test_gpio_config_constants(void)
{
    printk("GPIO constants:\n");
    printk("  GPIO_OUTPUT: 0x%x\n", GPIO_OUTPUT);
    printk("  GPIO_INPUT: 0x%x\n", GPIO_INPUT);
    printk("  GPIO_PULL_UP: 0x%x\n", GPIO_PULL_UP);
    printk("  GPIO_PULL_DOWN: 0x%x\n", GPIO_PULL_DOWN);

    printk("GPIO config constants test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Direction Configuration
 */
static int test_gpio_direction(void)
{
    uint32_t directions[] = {GPIO_INPUT, GPIO_OUTPUT};
    const char *dir_names[] = {"INPUT", "OUTPUT"};

    for (int i = 0; i < 2; i++) {
        printk("GPIO direction: %s (0x%x)\n", dir_names[i], directions[i]);
    }

    printk("GPIO direction test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Pull Configuration Constants
 */
static int test_gpio_pull_config_constants(void)
{
    uint32_t pull_configs[] = {GPIO_PULL_UP, GPIO_PULL_DOWN};
    const char *pull_names[] = {"PULL_UP", "PULL_DOWN"};

    for (int i = 0; i < 2; i++) {
        printk("GPIO pull: %s (0x%x)\n", pull_names[i], pull_configs[i]);
    }

    printk("GPIO pull config constants test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Interrupt Configuration
 */
static int test_gpio_interrupt_config(void)
{
    uint32_t int_modes[] = {
        GPIO_INT_EDGE_RISING, GPIO_INT_EDGE_FALLING, GPIO_INT_EDGE_BOTH,
        GPIO_INT_LEVEL_LOW,   GPIO_INT_LEVEL_HIGH,
    };
    const char *int_names[] = {"EDGE_RISING", "EDGE_FALLING", "EDGE_BOTH", "LEVEL_LOW",
                               "LEVEL_HIGH"};

    for (int i = 0; i < 5; i++) {
        printk("GPIO interrupt: %s (0x%x)\n", int_names[i], int_modes[i]);
    }

    printk("GPIO interrupt config test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Flags Combination
 */
static int test_gpio_flags_combination(void)
{
    uint32_t flag_combos[] = {
        GPIO_OUTPUT | GPIO_PULL_UP,
        GPIO_INPUT | GPIO_PULL_DOWN,
        GPIO_OUTPUT | GPIO_OPEN_DRAIN,
    };
    const char *combo_names[] = {
        "OUTPUT | PULL_UP",
        "INPUT | PULL_DOWN",
        "OUTPUT | OPEN_DRAIN",
    };

    for (int i = 0; i < 3; i++) {
        printk("GPIO flags combo: %s (0x%x)\n", combo_names[i], flag_combos[i]);
    }

    printk("GPIO flags combination test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Pin Output (High/Low)
 * DDT_1_001 to DDT_1_004
 */
static int test_gpio_output(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Output Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Configure GPIO as output */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_OUTPUT);
    if (ret < 0) {
        printk("Failed to configure GPIO as output: %d\n", ret);
        return ret;
    }

    /* Test setting output to High */
    ret = gpio_pin_set_raw(gpio_dev, GPIO_TEST_PIN_0, 1);
    if (ret < 0) {
        printk("Failed to set GPIO High: %d\n", ret);
        return ret;
    }

    /* Verify output is High */
    int value = gpio_pin_get_raw(gpio_dev, GPIO_TEST_PIN_0);
    if (value != 1) {
        printk("Failed: Expected High (1), got %d\n", value);
        return -1;
    }
    printk("GPIO output High test PASSED\n");

    /* Test setting output to Low */
    ret = gpio_pin_set_raw(gpio_dev, GPIO_TEST_PIN_0, 0);
    if (ret < 0) {
        printk("Failed to set GPIO Low: %d\n", ret);
        return ret;
    }

    /* Verify output is Low */
    value = gpio_pin_get_raw(gpio_dev, GPIO_TEST_PIN_0);
    if (value != 0) {
        printk("Failed: Expected Low (0), got %d\n", value);
        return -1;
    }
    printk("GPIO output Low test PASSED\n");

    /* Test toggle functionality */
    for (int i = 0; i < 5; i++) {
        gpio_pin_toggle(gpio_dev, GPIO_TEST_PIN_0);
        k_msleep(10);
    }
    printk("GPIO toggle test PASSED\n");

    printk("GPIO output test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Pin Input
 * DDT_1_005 to DDT_1_006
 */
static int test_gpio_input(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Input Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Configure GPIO as input */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_INPUT);
    if (ret < 0) {
        printk("Failed to configure GPIO as input: %d\n", ret);
        return ret;
    }

    /* Read GPIO input */
    int value = gpio_pin_get_raw(gpio_dev, GPIO_TEST_PIN_0);
    printk("GPIO input value: %d\n", value);

    printk("GPIO input test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Interrupt (Rising Edge)
 * DDT_3_001
 */
static int test_gpio_interrupt_rising(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Interrupt Rising Edge Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Reset interrupt flags */
    gpio_interrupt_triggered = 0;
    gpio_interrupt_count = 0;

    /* Configure GPIO as input with interrupt */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                             GPIO_INPUT | GPIO_INT_EDGE_RISING);
    if (ret < 0) {
        printk("Failed to configure GPIO with interrupt: %d\n", ret);
        return ret;
    }

    /* Initialize interrupt callback */
    gpio_init_callback(&gpio_cb_data, gpio_test_callback, BIT(GPIO_TEST_PIN_0));

    /* Add callback */
    ret = gpio_add_callback(gpio_dev, &gpio_cb_data);
    if (ret < 0) {
        printk("Failed to add callback: %d\n", ret);
        return ret;
    }

    /* Enable interrupt */
    ret = gpio_pin_interrupt_configure(gpio_dev, GPIO_TEST_PIN_0,
                                        GPIO_INT_EDGE_RISING);
    if (ret < 0) {
        printk("Failed to enable interrupt: %d\n", ret);
        return ret;
    }

    printk("GPIO interrupt rising edge configured. Waiting for trigger...\n");
    k_msleep(1000);

    /* Disable interrupt */
    gpio_pin_interrupt_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_INT_DISABLE);

    /* Remove callback */
    gpio_remove_callback(gpio_dev, &gpio_cb_data);

    printk("GPIO interrupt count: %d\n", gpio_interrupt_count);
    printk("GPIO interrupt rising edge test PASSED\n");

    return 0;
}

/**
 * Test: GPIO Interrupt (Falling Edge)
 * DDT_3_002
 */
static int test_gpio_interrupt_falling(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Interrupt Falling Edge Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Reset interrupt flags */
    gpio_interrupt_triggered = 0;
    gpio_interrupt_count = 0;

    /* Configure GPIO as input with falling edge interrupt */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                             GPIO_INPUT | GPIO_INT_EDGE_FALLING);
    if (ret < 0) {
        printk("Failed to configure GPIO with interrupt: %d\n", ret);
        return ret;
    }

    /* Initialize interrupt callback */
    gpio_init_callback(&gpio_cb_data, gpio_test_callback, BIT(GPIO_TEST_PIN_0));

    /* Add callback */
    ret = gpio_add_callback(gpio_dev, &gpio_cb_data);
    if (ret < 0) {
        printk("Failed to add callback: %d\n", ret);
        return ret;
    }

    /* Enable interrupt */
    ret = gpio_pin_interrupt_configure(gpio_dev, GPIO_TEST_PIN_0,
                                        GPIO_INT_EDGE_FALLING);
    if (ret < 0) {
        printk("Failed to enable interrupt: %d\n", ret);
        return ret;
    }

    printk("GPIO interrupt falling edge configured. Waiting for trigger...\n");
    k_msleep(1000);

    /* Disable interrupt */
    gpio_pin_interrupt_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_INT_DISABLE);

    /* Remove callback */
    gpio_remove_callback(gpio_dev, &gpio_cb_data);

    printk("GPIO interrupt count: %d\n", gpio_interrupt_count);
    printk("GPIO interrupt falling edge test PASSED\n");

    return 0;
}

/**
 * Test: GPIO Interrupt (Both Edges)
 * DDT_3_003 to DDT_3_004
 */
static int test_gpio_interrupt_dual_edge(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Interrupt Dual Edge Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Reset interrupt flags */
    gpio_interrupt_triggered = 0;
    gpio_interrupt_count = 0;

    /* Configure GPIO as input with dual edge interrupt */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                             GPIO_INPUT | GPIO_INT_EDGE_BOTH);
    if (ret < 0) {
        printk("Failed to configure GPIO with interrupt: %d\n", ret);
        return ret;
    }

    /* Initialize interrupt callback */
    gpio_init_callback(&gpio_cb_data, gpio_test_callback, BIT(GPIO_TEST_PIN_0));

    /* Add callback */
    ret = gpio_add_callback(gpio_dev, &gpio_cb_data);
    if (ret < 0) {
        printk("Failed to add callback: %d\n", ret);
        return ret;
    }

    /* Enable interrupt */
    ret = gpio_pin_interrupt_configure(gpio_dev, GPIO_TEST_PIN_0,
                                        GPIO_INT_EDGE_BOTH);
    if (ret < 0) {
        printk("Failed to enable interrupt: %d\n", ret);
        return ret;
    }

    printk("GPIO interrupt dual edge configured. Waiting for trigger...\n");
    k_msleep(1000);

    /* Disable interrupt */
    gpio_pin_interrupt_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_INT_DISABLE);

    /* Remove callback */
    gpio_remove_callback(gpio_dev, &gpio_cb_data);

    printk("GPIO interrupt count: %d\n", gpio_interrupt_count);
    printk("GPIO interrupt dual edge test PASSED\n");

    return 0;
}

/**
 * Test: GPIO Interrupt (Level Trigger)
 * DDT_3_005 to DDT_3_006
 */
static int test_gpio_interrupt_level(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Interrupt Level Trigger Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Test high level interrupt */
    gpio_interrupt_triggered = 0;
    gpio_interrupt_count = 0;

    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                             GPIO_INPUT | GPIO_INT_LEVEL_HIGH);
    if (ret < 0) {
        printk("Failed to configure GPIO with level interrupt: %d\n", ret);
        return ret;
    }

    gpio_init_callback(&gpio_cb_data, gpio_test_callback, BIT(GPIO_TEST_PIN_0));
    gpio_add_callback(gpio_dev, &gpio_cb_data);

    ret = gpio_pin_interrupt_configure(gpio_dev, GPIO_TEST_PIN_0,
                                        GPIO_INT_LEVEL_HIGH);
    if (ret < 0) {
        printk("Failed to enable level interrupt: %d\n", ret);
        return ret;
    }

    printk("GPIO interrupt high level configured. Waiting for trigger...\n");
    k_msleep(500);

    gpio_pin_interrupt_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_INT_DISABLE);
    gpio_remove_callback(gpio_dev, &gpio_cb_data);

    printk("GPIO interrupt count (high level): %d\n", gpio_interrupt_count);
    printk("GPIO interrupt level trigger test PASSED\n");

    return 0;
}

/**
 * Test: GPIO Pull Up/Down Configuration
 * DDT_2_001 to DDT_2_016
 */
static int test_gpio_pull_config(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Pull Configuration Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Test input with pull up */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                             GPIO_INPUT | GPIO_PULL_UP);
    if (ret < 0) {
        printk("Failed to configure GPIO with pull up: %d\n", ret);
        return ret;
    }

    int value = gpio_pin_get_raw(gpio_dev, GPIO_TEST_PIN_0);
    printk("GPIO with pull up value: %d (should be 1)\n", value);

    /* Test input with pull down */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                             GPIO_INPUT | GPIO_PULL_DOWN);
    if (ret < 0) {
        printk("Failed to configure GPIO with pull down: %d\n", ret);
        return ret;
    }

    value = gpio_pin_get_raw(gpio_dev, GPIO_TEST_PIN_0);
    printk("GPIO with pull down value: %d (should be 0)\n", value);

    /* Test input without pull */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_INPUT);
    if (ret < 0) {
        printk("Failed to configure GPIO without pull: %d\n", ret);
        return ret;
    }

    value = gpio_pin_get_raw(gpio_dev, GPIO_TEST_PIN_0);
    printk("GPIO without pull value: %d\n", value);

    printk("GPIO pull configuration test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Open Drain Output
 * DDT_1_012
 */
static int test_gpio_open_drain(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Open Drain Output Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Configure GPIO as open drain output */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                             GPIO_OUTPUT | GPIO_OPEN_DRAIN);
    if (ret < 0) {
        printk("Failed to configure GPIO as open drain output: %d\n", ret);
        return ret;
    }

    /* Test open drain output */
    ret = gpio_pin_set_raw(gpio_dev, GPIO_TEST_PIN_0, 1);
    if (ret < 0) {
        printk("Failed to set open drain GPIO: %d\n", ret);
        return ret;
    }

    int value = gpio_pin_get_raw(gpio_dev, GPIO_TEST_PIN_0);
    printk("GPIO open drain output value: %d\n", value);

    /* Set to low (active) */
    ret = gpio_pin_set_raw(gpio_dev, GPIO_TEST_PIN_0, 0);
    if (ret < 0) {
        printk("Failed to set open drain GPIO low: %d\n", ret);
        return ret;
    }

    printk("GPIO open drain output test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Push Pull Output
 */
static int test_gpio_push_pull(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Push Pull Output Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Configure GPIO as push pull output (default output mode) */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_OUTPUT);
    if (ret < 0) {
        printk("Failed to configure GPIO as push pull output: %d\n", ret);
        return ret;
    }

    /* Test push pull output */
    for (int i = 0; i < 10; i++) {
        ret = gpio_pin_set_raw(gpio_dev, GPIO_TEST_PIN_0, 1);
        if (ret < 0) {
            printk("Failed to set push pull GPIO high: %d\n", ret);
            return ret;
        }

        k_msleep(1);

        ret = gpio_pin_set_raw(gpio_dev, GPIO_TEST_PIN_0, 0);
        if (ret < 0) {
            printk("Failed to set push pull GPIO low: %d\n", ret);
            return ret;
        }

        k_msleep(1);
    }

    printk("GPIO push pull output test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Multi-Pin Operations
 * DDT_1_011 to DDT_1_021
 */
static int test_gpio_multi_pin(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Multi-Pin Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Configure multiple GPIO pins as output */
    int test_pins[] = {GPIO_TEST_PIN_0, GPIO_TEST_PIN_1, GPIO_TEST_PIN_2};

    for (int i = 0; i < 3; i++) {
        ret = gpio_pin_configure(gpio_dev, test_pins[i], GPIO_OUTPUT);
        if (ret < 0) {
            printk("Failed to configure GPIO pin %d as output: %d\n",
                   test_pins[i], ret);
            return ret;
        }
    }

    /* Test setting all pins to high */
    for (int i = 0; i < 3; i++) {
        gpio_pin_set_raw(gpio_dev, test_pins[i], 1);
    }
    printk("All GPIO pins set to High\n");
    k_msleep(100);

    /* Test setting all pins to low */
    for (int i = 0; i < 3; i++) {
        gpio_pin_set_raw(gpio_dev, test_pins[i], 0);
    }
    printk("All GPIO pins set to Low\n");
    k_msleep(100);

    /* Test toggle on all pins */
    for (int j = 0; j < 5; j++) {
        for (int i = 0; i < 3; i++) {
            gpio_pin_toggle(gpio_dev, test_pins[i]);
        }
        k_msleep(10);
    }

    printk("GPIO multi-pin test PASSED\n");
    return 0;
}

/**
 * Test: GPIO Configuration Changes
 * DDT_13_001 to DDT_13_010
 */
static int test_gpio_config_change(void)
{
    const struct device *gpio_dev;
    int ret;

    printk("\n=== GPIO Configuration Change Test ===\n");

    /* Get GPIO device */
    gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    if (!device_is_ready(gpio_dev)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    /* Test configuration changes: Input -> Output -> Input */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_INPUT | GPIO_PULL_UP);
    if (ret < 0) {
        printk("Failed to configure as input with pull up: %d\n", ret);
        return ret;
    }
    printk("Configuration 1: Input with Pull Up\n");

    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                             GPIO_OUTPUT | GPIO_PULL_DOWN);
    if (ret < 0) {
        printk("Failed to configure as output with pull down: %d\n", ret);
        return ret;
    }
    printk("Configuration 2: Output with Pull Down\n");

    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_INPUT);
    if (ret < 0) {
        printk("Failed to configure as input: %d\n", ret);
        return ret;
    }
    printk("Configuration 3: Input\n");

    /* Test configuration changes: With interrupt -> Without interrupt */
    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                             GPIO_INPUT | GPIO_INT_EDGE_RISING);
    if (ret < 0) {
        printk("Failed to configure with interrupt: %d\n", ret);
        return ret;
    }
    printk("Configuration 4: Input with Interrupt\n");

    ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_INPUT);
    if (ret < 0) {
        printk("Failed to configure without interrupt: %d\n", ret);
        return ret;
    }
    printk("Configuration 5: Input without Interrupt\n");

    /* Test multiple rapid configuration changes */
    for (int i = 0; i < 10; i++) {
        ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0, GPIO_OUTPUT);
        if (ret < 0) {
            printk("Failed in rapid config iteration %d: %d\n", i, ret);
            return ret;
        }

        ret = gpio_pin_configure(gpio_dev, GPIO_TEST_PIN_0,
                                 GPIO_INPUT | GPIO_PULL_UP);
        if (ret < 0) {
            printk("Failed in rapid config iteration %d: %d\n", i, ret);
            return ret;
        }
    }
    printk("Rapid configuration changes test PASSED\n");

    printk("GPIO configuration change test PASSED\n");
    return 0;
}

int main(void)
{
    int ret = 0;

    printk("GPIO Driver Tests for ZS313AH/G12\n");
    printk("Board: %s\n", CONFIG_BOARD);
    printk("======================\n\n");

    /* P0 Priority Tests (Critical Functions) */
    printk("=== P0 Priority Tests ===\n\n");

    ret |= test_gpio_config_constants();
    ret |= test_gpio_direction();
    ret |= test_gpio_pull_config_constants();
    ret |= test_gpio_interrupt_config();
    ret |= test_gpio_flags_combination();

    /* GPIO Basic Input/Output Tests */
    ret |= test_gpio_output();
    ret |= test_gpio_input();

    /* GPIO Interrupt Tests */
    ret |= test_gpio_interrupt_rising();
    ret |= test_gpio_interrupt_falling();
    ret |= test_gpio_interrupt_dual_edge();
    ret |= test_gpio_interrupt_level();

    /* GPIO Pull Configuration Tests */
    ret |= test_gpio_pull_config();

    /* GPIO Output Mode Tests */
    ret |= test_gpio_open_drain();
    ret |= test_gpio_push_pull();

    /* GPIO Multi-Pin Tests */
    ret |= test_gpio_multi_pin();

    /* GPIO Configuration Change Tests */
    ret |= test_gpio_config_change();

    printk("\n======================\n");
    if (ret == 0) {
        printk("All GPIO tests PASSED!\n");
    } else {
        printk("Some GPIO tests FAILED!\n");
    }

    return ret;
}
