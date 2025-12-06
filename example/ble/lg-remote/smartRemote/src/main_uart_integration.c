/*
 * Modified main.c with Android UART integration
 * Add these modifications to smartRemote/src/main.c
 */

// Add after includes at the top of the file:
/* UART device handle for Android communication */
static rt_device_t uart_device = RT_NULL;

/* Initialize UART for Android communication */
static void init_uart_for_android(void)
{
    // Change "uart1" to match your actual UART device name
    // Common names: "uart1", "uart2", "lpuart1", etc.
    uart_device = rt_device_find("uart1");
    
    if (uart_device != RT_NULL) {
        rt_device_open(uart_device, RT_DEVICE_FLAG_RDWR);
        rt_kprintf("UART initialized for Android communication\n");
    } else {
        rt_kprintf("Failed to find UART device\n");
    }
}

/* Send command to Android app via UART */
static void send_to_android(const char *command)
{
    if (uart_device != RT_NULL) {
        size_t len = rt_strlen(command);
        rt_device_write(uart_device, 0, command, len);
        rt_device_write(uart_device, 0, "\n", 1);  // Add newline terminator
        rt_kprintf("Sent to Android: %s\n", command);
    } else {
        rt_kprintf("UART not initialized, cannot send: %s\n", command);
    }
}

/* Replace the existing btn_event_handler function with this updated version: */
static void btn_event_handler(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_CLICKED) {
        lv_obj_t *btn = lv_event_get_target(e);
        const char *btn_text = (const char *)lv_obj_get_user_data(btn);
        
        if (btn_text) {
            rt_kprintf("Remote: %s pressed\n", btn_text);
            
            // Map button text to command and send to Android
            if (rt_strcmp(btn_text, LV_SYMBOL_VOLUME_MAX) == 0) {
                send_to_android("VOLUME_UP");
            } 
            else if (rt_strcmp(btn_text, LV_SYMBOL_VOLUME_MID) == 0) {
                send_to_android("VOLUME_DOWN");
            } 
            else if (rt_strcmp(btn_text, LV_SYMBOL_MUTE) == 0) {
                send_to_android("MUTE");
            } 
            else if (rt_strcmp(btn_text, "⯅") == 0) {
                send_to_android("UP");
            } 
            else if (rt_strcmp(btn_text, "⯆") == 0) {
                send_to_android("DOWN");
            } 
            else if (rt_strcmp(btn_text, "⯇") == 0) {
                send_to_android("LEFT");
            } 
            else if (rt_strcmp(btn_text, "⯈") == 0) {
                send_to_android("RIGHT");
            } 
            else if (rt_strcmp(btn_text, "OK") == 0) {
                send_to_android("OK");
            }
            else if (rt_strcmp(btn_text, "\xEF\x84\xB0") == 0) {
                // Microphone button - can be used for voice or custom function
                send_to_android("HOME");  // Map to HOME or customize
            }
            else if (rt_strcmp(btn_text, "POWER") == 0) {
                send_to_android("POWER");
            }
            else if (rt_strcmp(btn_text, "BACK") == 0) {
                send_to_android("BACK");
            }
            else if (rt_strcmp(btn_text, "\xEF\x80\x9C") == 0) {
                // Apps icon button
                send_to_android("MENU");
            }
            else if (rt_strcmp(btn_text, "\xEF\x83\x89") == 0) {
                // Remotes icon button
                send_to_android("SOURCE");
            }
            else {
                // For app names (Netflix, YouTube, etc.) and other text buttons
                // Send directly as-is
                send_to_android(btn_text);
            }
            
            /* Screen switching logic - keep existing behavior */
            if (rt_strcmp(btn_text, "\xEF\x80\x9C") == 0) {
                /* Apps button pressed */
                show_screen(screen_apps);
            } else if (rt_strcmp(btn_text, "\xEF\x83\x89") == 0) {
                /* Remotes button pressed */
                show_screen(screen_remotes);
            } else if (rt_strcmp(btn_text, "BACK") == 0) {
                /* Back button pressed */
                show_screen(screen_main);
            }
        }
    }
}

/* In the main() function, add UART initialization before UI creation: */
int main(void)
{
    rt_err_t ret = RT_EOK;
    rt_uint32_t ms;

    /* init littlevGL */
    ret = littlevgl2rtt_init("lcd");
    if (ret != RT_EOK)
    {
        return ret;
    }
    
    /* Initialize UART for Android communication */
    init_uart_for_android();
    
    /* CRITICAL: Initialize LVGL data pool */
    lv_ex_data_pool_init();
    
    /* Create the TV remote UI */
    create_remote_ui();

    while (1)
    {
        ms = lv_task_handler();
        rt_thread_mdelay(ms);
    }
    return RT_EOK;
}

/*
 * CONFIGURATION NOTES:
 * 
 * 1. UART Device Name:
 *    Change "uart1" in init_uart_for_android() to match your board's UART.
 *    Check your board's pin configuration and RT-Thread console output.
 * 
 * 2. UART Settings:
 *    Default: 115200 baud, 8N1
 *    If you need different settings, add:
 *    
 *    struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;
 *    config.baud_rate = BAUD_RATE_115200;
 *    config.data_bits = DATA_BITS_8;
 *    config.stop_bits = STOP_BITS_1;
 *    config.parity = PARITY_NONE;
 *    rt_device_control(uart_device, RT_DEVICE_CTRL_CONFIG, &config);
 * 
 * 3. Testing:
 *    Add this test function and call it from a button or menu:
 *    
 *    void test_uart_commands(void)
 *    {
 *        send_to_android("POWER");
 *        rt_thread_mdelay(500);
 *        send_to_android("VOLUME_UP");
 *        rt_thread_mdelay(500);
 *        send_to_android("NETFLIX");
 *    }
 * 
 * 4. Debugging:
 *    Monitor RT-Thread console for:
 *    - "UART initialized for Android communication" on startup
 *    - "Sent to Android: [command]" when buttons are pressed
 */
