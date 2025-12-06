#include "rtthread.h"
#include "bf0_hal.h"
#include "drv_io.h"
#include "littlevgl2rtt.h"
#include "lv_ex_data.h"
#include "lvgl.h"
#include "dfs_posix.h"

/* UART device handle for Android communication */
static rt_device_t uart_device = RT_NULL;

/* Declare fonts */
LV_FONT_DECLARE(lv_font_montserrat_10);
LV_FONT_DECLARE(lv_font_montserrat_12);
LV_FONT_DECLARE(lv_font_montserrat_14);
LV_FONT_DECLARE(lv_font_montserrat_20);
LV_FONT_DECLARE(lv_font_montserrat_24);

/* Color scheme matching the HTML UI */
#define COLOR_BG            lv_color_hex(0x05070b)
#define COLOR_SURFACE       lv_color_hex(0x191e2a)
#define COLOR_ACCENT        lv_color_hex(0x3f82ff)
#define COLOR_TEXT_PRIMARY  lv_color_hex(0xf7f8ff)
#define COLOR_TEXT_SECONDARY lv_color_hex(0xa7adbf)
#define COLOR_DANGER        lv_color_hex(0xff4b5c)
#define COLOR_SUCCESS       lv_color_hex(0x31c27c)
#define COLOR_DPAD_BG       lv_color_hex(0x121623)
#define COLOR_DPAD_BTN      lv_color_hex(0x272d42)

/* Global screen objects */
static lv_obj_t *screen_main;
static lv_obj_t *screen_apps;
static lv_obj_t *screen_remotes;

/* Initialize UART for Android communication */
static void init_uart_for_android(void)
{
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
        rt_device_write(uart_device, 0, "\n", 1);
        rt_kprintf("Sent to Android: %s\n", command);
    } else {
        rt_kprintf("UART not initialized, cannot send: %s\n", command);
    }
}

/* Screen switching function */
static void show_screen(lv_obj_t *screen_to_show)
{
    lv_obj_add_flag(screen_main, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(screen_apps, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(screen_remotes, LV_OBJ_FLAG_HIDDEN);
    
    lv_obj_clear_flag(screen_to_show, LV_OBJ_FLAG_HIDDEN);
}

/* Gesture event handler */
static void gesture_event_handler(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_GESTURE) {
        lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
        
        if (dir == LV_DIR_TOP) {
            /* Swipe up (bottom to top) - open apps drawer */
            if (!lv_obj_has_flag(screen_main, LV_OBJ_FLAG_HIDDEN)) {
                show_screen(screen_apps);
                rt_kprintf("Gesture: Swipe up - Opening apps\n");
            }
        } else if (dir == LV_DIR_BOTTOM) {
            /* Swipe down (top to bottom) - return to main */
            if (!lv_obj_has_flag(screen_apps, LV_OBJ_FLAG_HIDDEN) || 
                !lv_obj_has_flag(screen_remotes, LV_OBJ_FLAG_HIDDEN)) {
                show_screen(screen_main);
                rt_kprintf("Gesture: Swipe down - Back to main\n");
            }
        }
    }
}

/* Button event handler */
static void btn_event_handler(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_CLICKED) {
        lv_obj_t *btn = lv_event_get_target(e);
        const char *btn_text = (const char *)lv_obj_get_user_data(btn);
        
        if (btn_text) {
            rt_kprintf("Remote: %s pressed\n", btn_text);
            
            /* Map button text to command and send to Android */
            if (rt_strcmp(btn_text, LV_SYMBOL_VOLUME_MAX) == 0) {
                send_to_android("VOLUME_UP");
            } 
            else if (rt_strcmp(btn_text, LV_SYMBOL_VOLUME_MID) == 0) {
                send_to_android("VOLUME_DOWN");
            } 
            else if (rt_strcmp(btn_text, LV_SYMBOL_MUTE) == 0) {
                send_to_android("MUTE");
            } 
            else if (rt_strcmp(btn_text, "\xE2\xAF\x85") == 0) {
                send_to_android("UP");
            } 
            else if (rt_strcmp(btn_text, "\xE2\xAF\x86") == 0) {
                send_to_android("DOWN");
            } 
            else if (rt_strcmp(btn_text, "\xE2\xAF\x87") == 0) {
                send_to_android("LEFT");
            } 
            else if (rt_strcmp(btn_text, "\xE2\xAF\x88") == 0) {
                send_to_android("RIGHT");
            } 
            else if (rt_strcmp(btn_text, "OK") == 0) {
                send_to_android("OK");
            }
            else if (rt_strcmp(btn_text, "\xEF\x84\xB0") == 0) {
                send_to_android("HOME");
            }
            else if (rt_strcmp(btn_text, "POWER") == 0) {
                send_to_android("POWER");
            }
            else if (rt_strcmp(btn_text, "BACK") == 0) {
                send_to_android("BACK");
            }
            else if (rt_strcmp(btn_text, "\xEF\x80\x9C") == 0) {
                send_to_android("MENU");
            }
            else if (rt_strcmp(btn_text, "\xEF\x83\x89") == 0) {
                send_to_android("SOURCE");
            }
            else {
                /* For app names and other text buttons */
                send_to_android(btn_text);
            }
            
            /* Screen switching logic */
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

/* Create styled D-Pad/corner button */
static lv_obj_t *create_styled_btn(lv_obj_t *parent, const char *text, 
                                   lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h, 
                                   lv_color_t color, bool is_circular, bool has_glow)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_user_data(btn, (void *)text);
    
    /* Style the button */
    if (is_circular) {
        lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    } else {
        lv_obj_set_style_radius(btn, 16, 0);
    }
    
    lv_obj_set_style_bg_color(btn, color, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_100, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x505868), 0);
    lv_obj_set_style_border_opa(btn, LV_OPA_70, 0);
    
    /* Shadow */
    lv_obj_set_style_shadow_width(btn, has_glow ? 16 : 12, 0);
    lv_obj_set_style_shadow_color(btn, has_glow ? color : lv_color_black(), 0);
    lv_obj_set_style_shadow_opa(btn, has_glow ? LV_OPA_60 : LV_OPA_80, 0);
    lv_obj_set_style_shadow_ofs_y(btn, 8, 0);
    if (has_glow) {
        lv_obj_set_style_shadow_spread(btn, 0, 0);
    }
    
    /* Pressed state */
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x5a92ff), LV_STATE_PRESSED);
    lv_obj_set_style_shadow_ofs_y(btn, 4, LV_STATE_PRESSED);
    
    /* Label */
    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, COLOR_TEXT_PRIMARY, 0);
    
    if (is_circular) {
        lv_obj_set_style_text_font(label, &lv_font_montserrat_24, 0);
    } else {
        lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    }
    
    lv_obj_center(label);
    
    /* Add event handler */
    lv_obj_add_event_cb(btn, btn_event_handler, LV_EVENT_CLICKED, NULL);
    
    return btn;
}

/* Create Apps Grid Screen */
static void create_apps_screen(lv_obj_t *parent)
{
    lv_obj_set_style_bg_color(parent, COLOR_BG, 0);
    lv_obj_set_size(parent, 390, 450);
    lv_obj_set_pos(parent, 0, 0);
    
    /* Title */
    lv_obj_t *title = lv_label_create(parent);
    lv_label_set_text(title, "APPS");
    lv_obj_set_style_text_color(title, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_pos(title, 27, 22);
    
    /* Back button */
    lv_obj_t *back_btn = lv_btn_create(parent);
    lv_obj_set_pos(back_btn, 290, 15);
    lv_obj_set_size(back_btn, 60, 35);
    lv_obj_set_user_data(back_btn, (void *)"BACK");
    lv_obj_set_style_radius(back_btn, 16, 0);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x1a1f2b), 0);
    lv_obj_set_style_border_width(back_btn, 1, 0);
    lv_obj_set_style_border_color(back_btn, lv_color_hex(0x505868), 0);
    
    lv_obj_t *back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, "BACK");
    lv_obj_set_style_text_color(back_lbl, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_14, 0);
    lv_obj_center(back_lbl);
    lv_obj_add_event_cb(back_btn, btn_event_handler, LV_EVENT_CLICKED, NULL);
    
    /* Apps grid - 3 columns */
    const char *apps[] = {"YouTube", "Netflix", "Prime", "Zee5", "Hotstar", "JioTV"};
    int grid_x = 30;
    int grid_y = 80;
    int btn_w = 100;
    int btn_h = 85;
    int gap = 15;
    
    for (int i = 0; i < 6; i++) {
        int col = i % 3;
        int row = i / 3;
        int x = grid_x + col * (btn_w + gap);
        int y = grid_y + row * (btn_h + gap);
        
        lv_obj_t *app_btn = lv_btn_create(parent);
        lv_obj_set_size(app_btn, btn_w, btn_h);
        lv_obj_set_pos(app_btn, x, y);
        lv_obj_set_style_bg_color(app_btn, lv_color_hex(0x1a1f2b), 0);
        lv_obj_set_style_radius(app_btn, 16, 0);
        lv_obj_set_style_border_width(app_btn, 1, 0);
        lv_obj_set_style_border_color(app_btn, lv_color_hex(0x303845), 0);
        
        /* Add shadow for depth */
        lv_obj_set_style_shadow_width(app_btn, 10, 0);
        lv_obj_set_style_shadow_color(app_btn, lv_color_black(), 0);
        lv_obj_set_style_shadow_opa(app_btn, LV_OPA_60, 0);
        lv_obj_set_style_shadow_ofs_y(app_btn, 5, 0);
        
        /* Pressed state - bright accent color with glow */
        lv_obj_set_style_bg_color(app_btn, COLOR_ACCENT, LV_STATE_PRESSED);
        lv_obj_set_style_border_color(app_btn, lv_color_hex(0x70a0ff), LV_STATE_PRESSED);
        lv_obj_set_style_border_width(app_btn, 2, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_width(app_btn, 16, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_color(app_btn, COLOR_ACCENT, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_opa(app_btn, LV_OPA_80, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_spread(app_btn, 3, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_ofs_y(app_btn, 2, LV_STATE_PRESSED);
        lv_obj_set_style_transform_zoom(app_btn, 260, LV_STATE_PRESSED);  /* Scale up by 10% */
        
        lv_obj_t *lbl = lv_label_create(app_btn);
        lv_label_set_text(lbl, apps[i]);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_20, 0);
        lv_obj_center(lbl);
        
        lv_obj_set_user_data(app_btn, (void *)apps[i]);
        lv_obj_add_event_cb(app_btn, btn_event_handler, LV_EVENT_CLICKED, NULL);
    }
    
    lv_obj_add_flag(parent, LV_OBJ_FLAG_HIDDEN);
}

/* Create Remote Selector Screen */
static void create_remotes_screen(lv_obj_t *parent)
{
    lv_obj_set_style_bg_color(parent, COLOR_BG, 0);
    lv_obj_set_size(parent, 390, 450);
    lv_obj_set_pos(parent, 0, 0);
    
    /* Title */
    lv_obj_t *title = lv_label_create(parent);
    lv_label_set_text(title, "SELECT REMOTE");
    lv_obj_set_style_text_color(title, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_pos(title, 27, 22);
    
    /* Back button */
    lv_obj_t *back_btn = lv_btn_create(parent);
    lv_obj_set_pos(back_btn, 290, 15);
    lv_obj_set_size(back_btn, 60, 35);
    lv_obj_set_user_data(back_btn, (void *)"BACK");
    lv_obj_set_style_radius(back_btn, 16, 0);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0x1a1f2b), 0);
    lv_obj_set_style_border_width(back_btn, 1, 0);
    lv_obj_set_style_border_color(back_btn, lv_color_hex(0x505868), 0);
    
    lv_obj_t *back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, "BACK");
    lv_obj_set_style_text_color(back_lbl, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_14, 0);
    lv_obj_center(back_lbl);
    lv_obj_add_event_cb(back_btn, btn_event_handler, LV_EVENT_CLICKED, NULL);
    
    /* Make parent scrollable */
    lv_obj_set_scroll_dir(parent, LV_DIR_VER);
    lv_obj_set_style_pad_right(parent, 10, 0);
    
    /* Remote list */
    const char *remotes[] = {"Living Room TV", "Bedroom TV", "Guest Room TV", "Kitchen TV", "Study Room TV", "Basement TV", "Garage TV", "Kids Room TV"};
    const char *types[] = {"Android TV  •  Wi-Fi", "Smart TV  •  Bluetooth", "Android TV  •  Wi-Fi", "LCD TV  •  IR", "Smart TV  •  Wi-Fi", "LED TV  •  IR", "Basic TV  •  IR", "Smart TV  •  Bluetooth"};
    int list_y = 80;
    
    for (int i = 0; i < 8; i++) {
        lv_obj_t *tile = lv_obj_create(parent);
        lv_obj_set_size(tile, 350, 75);
        lv_obj_set_pos(tile, 20, list_y + i * 85);
        lv_obj_set_style_bg_color(tile, lv_color_hex(0x1a1f2b), 0);
        lv_obj_set_style_radius(tile, 16, 0);
        lv_obj_set_style_border_width(tile, 1, 0);
        lv_obj_set_style_border_color(tile, lv_color_hex(0x303845), 0);
        lv_obj_set_style_pad_all(tile, 15, 0);
        lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
        
        lv_obj_t *name_lbl = lv_label_create(tile);
        lv_label_set_text(name_lbl, remotes[i]);
        lv_obj_set_style_text_font(name_lbl, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(name_lbl, COLOR_TEXT_PRIMARY, 0);
        lv_obj_set_pos(name_lbl, 0, 5);
        
        lv_obj_t *type_lbl = lv_label_create(tile);
        lv_label_set_text(type_lbl, types[i]);
        lv_obj_set_style_text_font(type_lbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(type_lbl, COLOR_TEXT_SECONDARY, 0);
        lv_obj_set_pos(type_lbl, 0, 35);
        
        lv_obj_set_user_data(tile, (void *)remotes[i]);
        lv_obj_add_event_cb(tile, btn_event_handler, LV_EVENT_CLICKED, NULL);
        lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
    }
    
    lv_obj_add_flag(parent, LV_OBJ_FLAG_HIDDEN);
}

/* Create the Main TV Remote Screen */
static void create_main_remote_screen(lv_obj_t *parent)
{
    lv_obj_set_style_bg_color(parent, COLOR_BG, 0);
    lv_obj_set_size(parent, 390, 450);
    lv_obj_set_pos(parent, 0, 0);
    
    /* Top Bar Container */
    lv_obj_t *top_bar = lv_obj_create(parent);
    lv_obj_set_size(top_bar, 370, 65);
    lv_obj_set_pos(top_bar, 10, 40);
    lv_obj_set_style_bg_opa(top_bar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(top_bar, 0, 0);
    lv_obj_set_style_pad_all(top_bar, 0, 0);
    
    /* Left side - Remote name and status */
    lv_obj_t *remote_name = lv_label_create(top_bar);
    lv_label_set_text(remote_name, "Living Room TV");
    lv_obj_set_style_text_color(remote_name, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(remote_name, &lv_font_montserrat_20, 0);
    lv_obj_set_pos(remote_name, 10, 0);
    
    /* Status with dot */
    lv_obj_t *status_cont = lv_obj_create(top_bar);
    lv_obj_set_size(status_cont, 150, 20);
    lv_obj_set_pos(status_cont, 0, 24);
    lv_obj_set_style_bg_opa(status_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(status_cont, 0, 0);
    lv_obj_set_style_pad_all(status_cont, 0, 0);
    
    /* Green status dot */
    lv_obj_t *dot = lv_obj_create(status_cont);
    lv_obj_set_size(dot, 8, 8);
    lv_obj_set_pos(dot, 0, 6);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, COLOR_SUCCESS, 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_set_style_shadow_width(dot, 8, 0);
    lv_obj_set_style_shadow_color(dot, COLOR_SUCCESS, 0);
    lv_obj_set_style_shadow_opa(dot, LV_OPA_40, 0);
    
    lv_obj_t *status = lv_label_create(status_cont);
    lv_label_set_text(status, "Connected  |  Wi-Fi");
    lv_obj_set_style_text_color(status, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(status, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(status, 12, 3);
    
    /* Right side - Chip and icon buttons */
    /* "Remote" chip */
    lv_obj_t *chip = lv_obj_create(top_bar);
    lv_obj_set_size(chip, 90, 38);
    lv_obj_set_pos(chip, 180, 13);
    lv_obj_set_style_radius(chip, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(chip, lv_color_hex(0x1a1f2b), 0);
    lv_obj_set_style_border_width(chip, 1, 0);
    lv_obj_set_style_border_color(chip, lv_color_hex(0x303845), 0);
    lv_obj_set_style_pad_all(chip, 0, 0);
    
    lv_obj_t *chip_lbl = lv_label_create(chip);
    lv_label_set_text(chip_lbl, "REMOTE");
    lv_obj_set_style_text_color(chip_lbl, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(chip_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_pos(chip_lbl, 17, 10);  // Set position here, e.g., x=10, y=10
    
    /* Icon button 1 - Apps grid */
    lv_obj_t *icon_btn1 = create_styled_btn(top_bar, "\xEF\x80\x9C", 281, 12, 40, 40, lv_color_hex(0x1a1f2b), true, false);
    
    /* Icon button 2 - Menu list */
    lv_obj_t *icon_btn2 = create_styled_btn(top_bar, "\xEF\x83\x89", 330, 12, 40, 40, lv_color_hex(0x1a1f2b), true, false);
    
    /* Central position for D-Pad */
    int center_x = 195;
    int center_y = 275;
    
    /* Large circular D-Pad background */
    lv_obj_t *dpad_outer = lv_obj_create(parent);
    lv_obj_set_size(dpad_outer, 260, 260);
    lv_obj_set_pos(dpad_outer, center_x - 130, center_y - 130);
    lv_obj_set_style_radius(dpad_outer, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dpad_outer, COLOR_DPAD_BG, 0);
    lv_obj_set_style_border_width(dpad_outer, 1, 0);
    lv_obj_set_style_border_color(dpad_outer, lv_color_hex(0x303850), 0);
    lv_obj_set_style_shadow_width(dpad_outer, 20, 0);
    lv_obj_set_style_shadow_color(dpad_outer, lv_color_black(), 0);
    lv_obj_set_style_shadow_opa(dpad_outer, LV_OPA_80, 0);
    lv_obj_set_style_shadow_ofs_y(dpad_outer, 10, 0);
    lv_obj_set_style_pad_all(dpad_outer, 0, 0);
    
    /* D-Pad directional buttons */
    create_styled_btn(parent, LV_SYMBOL_UP, center_x - 35, center_y - 105, 70, 60, COLOR_DPAD_BTN, false, false);
    create_styled_btn(parent, LV_SYMBOL_DOWN, center_x - 35, center_y + 45, 70, 60, COLOR_DPAD_BTN, false, false);
    create_styled_btn(parent, LV_SYMBOL_LEFT, center_x - 109, center_y - 25, 70, 50, COLOR_DPAD_BTN, false, false);
    create_styled_btn(parent, LV_SYMBOL_RIGHT, center_x + 39, center_y - 25, 70, 50, COLOR_DPAD_BTN, false, false);
    
    /* Center OK button - Large circular with blue glow */
    lv_obj_t *btn_ok = lv_btn_create(parent);
    lv_obj_set_size(btn_ok, 95, 95);
    lv_obj_set_pos(btn_ok, center_x - 47, center_y - 47);
    lv_obj_set_user_data(btn_ok, (void *)"OK");
    lv_obj_set_style_radius(btn_ok, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn_ok, COLOR_ACCENT, 0);
    lv_obj_set_style_border_width(btn_ok, 1, 0);
    lv_obj_set_style_border_color(btn_ok, lv_color_hex(0x70a0ff), 0);
    lv_obj_set_style_shadow_width(btn_ok, 18, 0);
    lv_obj_set_style_shadow_color(btn_ok, COLOR_ACCENT, 0);
    lv_obj_set_style_shadow_opa(btn_ok, LV_OPA_60, 0);
    lv_obj_set_style_shadow_spread(btn_ok, 5, 0);
    lv_obj_set_style_shadow_ofs_y(btn_ok, 0, 0);
    
    lv_obj_t *ok_lbl = lv_label_create(btn_ok);
    lv_label_set_text(ok_lbl, "OK");
    lv_obj_set_style_text_color(ok_lbl, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(ok_lbl, &lv_font_montserrat_20, 0);
    lv_obj_center(ok_lbl);
    lv_obj_add_event_cb(btn_ok, btn_event_handler, LV_EVENT_CLICKED, NULL);
    
    /* Corner buttons around D-pad */
    /* Top-left: Volume Up */
    create_styled_btn(parent, LV_SYMBOL_VOLUME_MAX, center_x - 168, center_y - 168, 70, 70, COLOR_SURFACE, true, false);
    
    /* Top-right: Mute */
    create_styled_btn(parent, LV_SYMBOL_MUTE, center_x + 93, center_y - 168, 70, 70, COLOR_SURFACE, true, false);
    
    /* Bottom-left: Volume Down */
    create_styled_btn(parent, LV_SYMBOL_VOLUME_MID, center_x - 168, center_y + 93, 70, 70, COLOR_SURFACE, true, false);
    
    /* Bottom-right: Mic (Red with glow) */
    create_styled_btn(parent, "\xEF\x84\xB0", center_x + 93, center_y + 93, 75, 75, COLOR_DANGER, true, true);
}

/* Create all screens and initialize UI */
static void create_remote_ui(void)
{
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, COLOR_BG, 0);
    
    /* Create all three screens */
    screen_main = lv_obj_create(scr);
    screen_apps = lv_obj_create(scr);
    screen_remotes = lv_obj_create(scr);
    
    /* Make screens full-screen without padding/borders */
    lv_obj_t *screens[] = {screen_main, screen_apps, screen_remotes};
    for (int i = 0; i < 3; i++) {
        lv_obj_set_style_pad_all(screens[i], 0, 0);
        lv_obj_set_style_border_width(screens[i], 0, 0);
        
        /* Add gesture support to all screens */
        lv_obj_add_event_cb(screens[i], gesture_event_handler, LV_EVENT_GESTURE, NULL);
        lv_obj_clear_flag(screens[i], LV_OBJ_FLAG_GESTURE_BUBBLE);
    }
    
    /* Create content for each screen */
    create_main_remote_screen(screen_main);
    create_apps_screen(screen_apps);
    create_remotes_screen(screen_remotes);
    
    /* Show main screen by default */
    show_screen(screen_main);
}

#ifndef BSP_USING_PC_SIMULATOR
#ifndef FS_REGION_START_ADDR
    #error "Need to define file system start address!"
#else
    #define FS_ROOT "root"
#endif

extern void register_mtd_device(uint32_t address, uint32_t size, char *name);
int mnt_init(void)
{
    register_mtd_device(FS_REGION_START_ADDR, FS_REGION_SIZE, FS_ROOT);
    if (dfs_mount(FS_ROOT, "/", "elm", 0, 0) == 0)
    {
        rt_kprintf("mount fs on flash to root success\n");
    }
    else
    {
        rt_kprintf("mount fs on flash to root fail\n");
        if (dfs_mkfs("elm", FS_ROOT) == 0)
        {
            rt_kprintf("make elm fs on flash sucess, mount again\n");
            if (dfs_mount(FS_ROOT, "/", "elm", 0, 0) == 0)
                rt_kprintf("mount fs on flash success\n");
            else
                rt_kprintf("mount to fs on flash fail\n");
        }
        else
            rt_kprintf("dfs_mkfs elm flash fail\n");
    }
    return RT_EOK;
}
INIT_ENV_EXPORT(mnt_init);
#endif

/**
  * @brief  Main program
  * @param  None
  * @retval 0 if success, otherwise failure number
  */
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
