#include "rtthread.h"
#include "bf0_hal.h"
#include "drv_io.h"
#include "littlevgl2rtt.h"
#include "lv_ex_data.h"
#include "lvgl.h"
#include "dfs_posix.h"

/* BLE includes */
#include <rtdevice.h>
#include <board.h>
#include <string.h>
#include <stdlib.h>
#include <drv_gpio.h>

#include "bf0_ble_gap.h"
#include "bf0_sibles.h"
#include "bf0_sibles_internal.h"
#include "bf0_sibles_advertising.h"
#include "ble_connection_manager.h"

#define LOG_TAG "ble_app"
#include "log.h"

/* Declare fonts */
LV_FONT_DECLARE(lv_font_montserrat_10);
LV_FONT_DECLARE(lv_font_montserrat_12);
LV_FONT_DECLARE(lv_font_montserrat_14);
LV_FONT_DECLARE(lv_font_montserrat_20);
LV_FONT_DECLARE(lv_font_montserrat_24);

/* BLE app environment */
typedef struct app_env_t
{
    uint8_t is_power_on;
    uint8_t conn_idx;
    uint8_t is_bg_adv_on;
    struct
    {
        bd_addr_t peer_addr;
        uint16_t mtu;
        uint16_t conn_interval;
        uint8_t peer_addr_type;
    } conn_para;
    struct
    {
        sibles_hdl srv_handle;
        uint32_t data;
        uint8_t is_config_on;
    } data;
    rt_timer_t time_handle;
    rt_timer_t write_time_handle;
    rt_mailbox_t mb_handle;
    uint8_t is_adv_on;
} app_env_t;
static app_env_t *ble_app_get_env(void);
static void button_press_callback(void);
static void ble_app_start_send_thread();
static void ble_app_start_send_thread();

#ifdef BT_FINSH
    #include "bts2_app_interface.h"
#endif

/* Button component definitions */
#define BUTTON_PIN BSP_KEY1_PIN  // Use the board's defined key pin
static rt_thread_t button_thread = RT_NULL;

enum ble_app_att_list
{
    BLE_APP_SVC,
    BLE_APP_CHAR,
    BLE_APP_CHAR_VALUE,
    BLE_APP_CLIENT_CHAR_CONFIG_DESCRIPTOR,
    BLE_APP_ATT_NB
};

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
#define COLOR_DPAD_BG       lv_color_hex(0x121623)
#define COLOR_DPAD_BTN      lv_color_hex(0x272d42)
/* 24 * 1.25 = 30ms */
#define BLE_APP_HIGH_PERFORMANCE_INTERVAL (24)
#define BLE_APP_TIMEOUT_INTERVAL (5000)

static const uint8_t app_svc_uuid[16] = {
    0x73, 0x69, 0x66, 0x6c,
    0x69, 0x5f, 0x61, 0x70,
    0x70, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00
};

static const uint8_t app_chara_uuid[16] = {
    0x73, 0x69, 0x66, 0x6c,
    0x69, 0x5f, 0x61, 0x70,
    0x70, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00
};

#define pri_svc_uuid_data {0x00, 0x28, 0,0,0,0,0,0,0,0,0,0,0,0,0,0}
#define char_uuid_data {0x03, 0x28, 0,0,0,0,0,0,0,0,0,0,0,0,0,0}
#define cccd_uuid_data {0x02, 0x29, 0,0,0,0,0,0,0,0,0,0,0,0,0,0}
#define app_chara_uuid_data {0x73, 0x69, 0x66, 0x6c, 0x69, 0x5f, 0x61, 0x70, 0x70, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}

/* Global screen objects */
static lv_obj_t *screen_main;
static lv_obj_t *screen_apps;
static lv_obj_t *screen_remotes;

/* BLE globals */
static app_env_t g_app_env;
static rt_mailbox_t g_app_mb;

BLE_GATT_SERVICE_DEFINE_128(app_att_db)
{
    // Service declaration
    BLE_GATT_SERVICE_DECLARE(BLE_APP_SVC, pri_svc_uuid_data, BLE_GATT_PERM_READ_ENABLE),
                             // Characteristic  declaration
                             BLE_GATT_CHAR_DECLARE(BLE_APP_CHAR, char_uuid_data, BLE_GATT_PERM_READ_ENABLE),
                             // Characteristic value config
                             BLE_GATT_CHAR_VALUE_DECLARE(BLE_APP_CHAR_VALUE, app_chara_uuid_data,
                                     BLE_GATT_PERM_READ_ENABLE | BLE_GATT_PERM_WRITE_REQ_ENABLE |
                                     BLE_GATT_PERM_WRITE_COMMAND_ENABLE | BLE_GATT_PERM_NOTIFY_ENABLE,
                                     BLE_GATT_VALUE_PERM_UUID_128 | BLE_GATT_VALUE_PERM_RI_ENABLE,
                                     1024),
                             // Descriptor config
                             BLE_GATT_DESCRIPTOR_DECLARE(BLE_APP_CLIENT_CHAR_CONFIG_DESCRIPTOR, cccd_uuid_data,
                                     BLE_GATT_PERM_READ_ENABLE | BLE_GATT_PERM_WRITE_REQ_ENABLE, BLE_GATT_VALUE_PERM_RI_ENABLE, 2),
};

SIBLES_ADVERTISING_CONTEXT_DECLAR(g_app_advertising_bg_context);
static void ble_write_to_remote();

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
        } else if (dir == LV_DIR_LEFT) {
            /* Swipe left (right to left) - open remotes drawer */
            if (!lv_obj_has_flag(screen_main, LV_OBJ_FLAG_HIDDEN)) {
                show_screen(screen_remotes);
                rt_kprintf("Gesture: Swipe left - Opening remotes\n");
            }
        } else if (dir == LV_DIR_RIGHT) {
            /* Swipe right (left to right) - send BACK command to TV */
            if (!lv_obj_has_flag(screen_main, LV_OBJ_FLAG_HIDDEN)) {
                /* Send BACK button value */
                app_env_t *env = ble_app_get_env();
                uint32_t button_value = 12; // BACK
                env->data.data = button_value;
                
                if (env->is_power_on && env->conn_idx < 0xFF) {
                    sibles_value_t value;
                    value.hdl = env->data.srv_handle;
                    value.idx = BLE_APP_CHAR_VALUE;
                    value.len = 4;
                    value.value = (uint8_t *)&env->data.data;
                    sibles_write_value(env->conn_idx, &value);
                    rt_kprintf("Gesture: Swipe right - Sending BACK command\n");
                }
            } else if (!lv_obj_has_flag(screen_apps, LV_OBJ_FLAG_HIDDEN) || 
                       !lv_obj_has_flag(screen_remotes, LV_OBJ_FLAG_HIDDEN)) {
                /* In drawer screens, swipe right goes back to main */
                show_screen(screen_main);
                rt_kprintf("Gesture: Swipe right - Back to main\n");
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
            
            /* Send BLE notification with button value */
            app_env_t *env = ble_app_get_env();
            uint32_t button_value = 0;
            
            /* Map button text to value */
            if (rt_strcmp(btn_text, "OK") == 0) {
                button_value = 1;
            } else if (rt_strcmp(btn_text, LV_SYMBOL_UP) == 0) {
                button_value = 2;
            } else if (rt_strcmp(btn_text, LV_SYMBOL_DOWN) == 0) {
                button_value = 3;
            } else if (rt_strcmp(btn_text, LV_SYMBOL_LEFT) == 0) {
                button_value = 4;
            } else if (rt_strcmp(btn_text, LV_SYMBOL_RIGHT) == 0) {
                button_value = 5;
            } else if (rt_strcmp(btn_text, LV_SYMBOL_VOLUME_MAX) == 0) {
                button_value = 6;  // Volume Up
            } else if (rt_strcmp(btn_text, LV_SYMBOL_VOLUME_MID) == 0) {
                button_value = 7;  // Volume Down
            } else if (rt_strcmp(btn_text, LV_SYMBOL_MUTE) == 0) {
                button_value = 8;  // Mute
            } else if (rt_strcmp(btn_text, LV_SYMBOL_HOME) == 0) {
                button_value = 19; // Home
            } else if (rt_strcmp(btn_text, "\xEF\x80\x9C") == 0) {
                button_value = 10; // Apps
            } else if (rt_strcmp(btn_text, "\xEF\x83\x89") == 0) {
                button_value = 11; // Remotes
            } else if (rt_strcmp(btn_text, "BACK") == 0) {
                button_value = 12;
            } else if (rt_strcmp(btn_text, "YouTube") == 0) {
                button_value = 13;
            } else if (rt_strcmp(btn_text, "Netflix") == 0) {
                button_value = 14;
            } else if (rt_strcmp(btn_text, "Prime") == 0) {
                button_value = 15;
            } else if (rt_strcmp(btn_text, "Zee5") == 0) {
                button_value = 16;
            } else if (rt_strcmp(btn_text, "Hotstar") == 0) {
                button_value = 17;
            } else if (rt_strcmp(btn_text, "JioTV") == 0) {
                button_value = 18;
            } else {
                // For app buttons or others, use a default or hash
                button_value = 99;
            }
            
            env->data.data = button_value;
            
            // Send notification to connected device
            if (env->is_power_on && env->conn_idx < 0xFF) {
                sibles_value_t value;
                value.hdl = env->data.srv_handle;
                value.idx = BLE_APP_CHAR_VALUE;
                value.len = 4;
                value.value = (uint8_t *)&env->data.data;
                sibles_write_value(env->conn_idx, &value);
                LOG_I("Button press notification sent, value: %d", env->data.data);
            }
            
            /* Screen switching logic removed - now handled by gestures */ else if (rt_strcmp(btn_text, "BACK") == 0) {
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

/* BLE functions */
static app_env_t *ble_app_get_env(void)
{
    return &g_app_env;
}

static void button_press_callback(void)
{
    rt_kprintf("Button pressed\n");
    LOG_I("Button pressed via BLE peripheral");

    app_env_t *env = ble_app_get_env();
    env->data.data++; // Increment counter on each button press

    // Send notification to connected device
    if (env->is_power_on && env->conn_idx < 0xFF) // Assuming conn_idx is valid if < 0xFF
    {
        sibles_value_t value;
        value.hdl = env->data.srv_handle;
        value.idx = BLE_APP_CHAR_VALUE;
        value.len = 4;
        value.value = (uint8_t *)&env->data.data;
        sibles_write_value(env->conn_idx, &value);
        LOG_I("Button press notification sent, value: %d", env->data.data);
    }
}

static uint8_t ble_app_background_advertising_event(uint8_t event, void *context, void *data)
{
    switch (event)
    {
    case SIBLES_ADV_EVT_ADV_STARTED:
    {
        sibles_adv_evt_startted_t *evt = (sibles_adv_evt_startted_t *)data;
        LOG_I("Broadcast ADV start resutl %d, mode %d\r\n", evt->status, evt->adv_mode);
        break;
    }
    case SIBLES_ADV_EVT_ADV_STOPPED:
    {
        sibles_adv_evt_stopped_t *evt = (sibles_adv_evt_stopped_t *)data;
        LOG_I("Broadcast ADV stopped reason %d, mode %d\r\n", evt->reason, evt->adv_mode);
        break;
    }
    default:
        break;
    }
    return 0;
}

/* Enable advertise via advertising service. */
static void ble_app_bg_advertising_start(void)
{
    sibles_advertising_para_t para = {0};
    uint8_t ret;

    char local_name[] = "SIFLI_BG_INFO";
    uint8_t manu_additnal_data[] = {0x20, 0xC4, 0x00, 0x91};
    uint16_t manu_company_id = SIG_SIFLI_COMPANY_ID;

    para.own_addr_type = GAPM_GEN_NON_RSLV_ADDR;
    para.config.adv_mode = SIBLES_ADV_BROADCAST_MODE;
    /* Keep advertising till disable it or connected. */
    para.config.mode_config.broadcast_config.duration = 0x0;
    para.config.mode_config.broadcast_config.interval = 0x140;
    para.config.max_tx_pwr = 0x7F;
    /* Advertising will re-start after disconnected. */
    para.config.is_auto_restart = 1;
    /* Scan rsp data is same as advertising data. */
    para.config.is_rsp_data_duplicate = 1;

    /* Prepare name filed .*/
    para.adv_data.completed_name = rt_malloc(rt_strlen(local_name) + sizeof(sibles_adv_type_name_t));
    para.adv_data.completed_name->name_len = rt_strlen(local_name);
    rt_memcpy(para.adv_data.completed_name->name, local_name, para.adv_data.completed_name->name_len);

    /* Prepare manufacturer filed .*/
    para.adv_data.manufacturer_data = rt_malloc(sizeof(sibles_adv_type_manufacturer_data_t) + sizeof(manu_additnal_data));
    para.adv_data.manufacturer_data->company_id = manu_company_id;
    para.adv_data.manufacturer_data->data_len = sizeof(manu_additnal_data);
    rt_memcpy(para.adv_data.manufacturer_data->additional_data, manu_additnal_data, sizeof(manu_additnal_data));

    para.evt_handler = ble_app_background_advertising_event;

    ret = sibles_advertising_init(g_app_advertising_bg_context, &para);
    if (ret == SIBLES_ADV_NO_ERR)
    {
        sibles_advertising_start(g_app_advertising_bg_context);
    }

    rt_free(para.adv_data.completed_name);
    rt_free(para.adv_data.manufacturer_data);
}

SIBLES_ADVERTISING_CONTEXT_DECLAR(g_app_advertising_context);

static uint8_t ble_app_advertising_event(uint8_t event, void *context, void *data)
{
    app_env_t *env = ble_app_get_env();

    switch (event)
    {
    case SIBLES_ADV_EVT_ADV_STARTED:
    {
        sibles_adv_evt_startted_t *evt = (sibles_adv_evt_startted_t *)data;
        if (!env->is_bg_adv_on)
        {
            env->is_bg_adv_on = 1;
            ble_app_bg_advertising_start();
        }
        LOG_I("ADV start resutl %d, mode %d\r\n", evt->status, evt->adv_mode);
        break;
    }
    case SIBLES_ADV_EVT_ADV_STOPPED:
    {
        sibles_adv_evt_stopped_t *evt = (sibles_adv_evt_stopped_t *)data;
        LOG_I("ADV stopped reason %d, mode %d\r\n", evt->reason, evt->adv_mode);
        break;
    }
    default:
        break;
    }
    return 0;
}

#define DEFAULT_LOCAL_NAME "SIFLI_APP"
#define EXAMPLE_LOCAL_NAME "SIFLI_EXAMPLE"
/* Enable advertise via advertising service. */
static void ble_app_advertising_start(void)
{
    app_env_t *env = ble_app_get_env();
    if (env->is_adv_on) return;
    env->is_adv_on = 1;

    sibles_advertising_para_t para = {0};
    uint8_t ret;

    char local_name[31] = {0};
    uint8_t manu_additnal_data[] = {0x20, 0xC4, 0x00, 0x91};
    uint16_t manu_company_id = SIG_SIFLI_COMPANY_ID;
    bd_addr_t addr;
    ret = ble_get_public_address(&addr);
    if (ret == HL_ERR_NO_ERROR)
        rt_snprintf(local_name, 31, "SIFLI_APP-%x-%x-%x-%x-%x-%x", addr.addr[0], addr.addr[1], addr.addr[2], addr.addr[3], addr.addr[4], addr.addr[5]);
    else
        memcpy(local_name, DEFAULT_LOCAL_NAME, sizeof(DEFAULT_LOCAL_NAME));

    ble_gap_dev_name_t *dev_name = malloc(sizeof(ble_gap_dev_name_t) + strlen(local_name));
    dev_name->len = strlen(local_name);
    memcpy(dev_name->name, local_name, dev_name->len);
    ble_gap_set_dev_name(dev_name);
    free(dev_name);

    para.own_addr_type = GAPM_STATIC_ADDR;
    para.config.adv_mode = SIBLES_ADV_CONNECT_MODE;
    /* Keep advertising till disable it or connected. */
    para.config.mode_config.conn_config.duration = 0x0;
    para.config.mode_config.conn_config.interval = 0x30;
    para.config.max_tx_pwr = 0x7F;
    /* Advertising will re-start after disconnected. */
    para.config.is_auto_restart = 1;
    /* Scan rsp data is same as advertising data. */
    //para.config.is_rsp_data_duplicate = 1;

    /* Prepare name filed. Due to name is too long to put adv data, put it to rsp data.*/
    para.rsp_data.completed_name = rt_malloc(rt_strlen(local_name) + sizeof(sibles_adv_type_name_t));
    para.rsp_data.completed_name->name_len = rt_strlen(local_name);
    rt_memcpy(para.rsp_data.completed_name->name, local_name, para.rsp_data.completed_name->name_len);

    /* Prepare manufacturer filed .*/
    para.adv_data.manufacturer_data = rt_malloc(sizeof(sibles_adv_type_manufacturer_data_t) + sizeof(manu_additnal_data));
    para.adv_data.manufacturer_data->company_id = manu_company_id;
    para.adv_data.manufacturer_data->data_len = sizeof(manu_additnal_data);
    rt_memcpy(para.adv_data.manufacturer_data->additional_data, manu_additnal_data, sizeof(manu_additnal_data));

    para.evt_handler = ble_app_advertising_event;

    ret = sibles_advertising_init(g_app_advertising_context, &para);
    if (ret == SIBLES_ADV_NO_ERR)
    {
        sibles_advertising_start(g_app_advertising_context);
    }

    rt_free(para.rsp_data.completed_name);
    rt_free(para.adv_data.manufacturer_data);
}

static void update_adv_content()
{
    sibles_advertising_para_t para = {0};

    char temp_name[31] = {0};
    memcpy(temp_name, EXAMPLE_LOCAL_NAME, sizeof(EXAMPLE_LOCAL_NAME));

    para.rsp_data.completed_name = rt_malloc(rt_strlen(temp_name) + sizeof(sibles_adv_type_name_t));
    para.rsp_data.completed_name->name_len = rt_strlen(temp_name);
    rt_memcpy(para.rsp_data.completed_name->name, temp_name, para.rsp_data.completed_name->name_len);

    uint8_t manu_additnal_data[] = {0x23, 0x33, 0x33, 0x33};
    uint16_t manu_company_id = SIG_SIFLI_COMPANY_ID;
    para.adv_data.manufacturer_data = rt_malloc(sizeof(sibles_adv_type_manufacturer_data_t) + sizeof(manu_additnal_data));
    para.adv_data.manufacturer_data->company_id = manu_company_id;
    para.adv_data.manufacturer_data->data_len = sizeof(manu_additnal_data);
    rt_memcpy(para.adv_data.manufacturer_data->additional_data, manu_additnal_data, sizeof(manu_additnal_data));

    uint8_t ret = sibles_advertising_update_adv_and_scan_rsp_data(g_app_advertising_context, &para.adv_data, &para.rsp_data);
    LOG_I("update adv %d", ret);

    rt_free(para.rsp_data.completed_name);
    rt_free(para.adv_data.manufacturer_data);
}

// Hanlde read operation
uint8_t *ble_app_gatts_get_cbk(uint8_t conn_idx, uint8_t idx, uint16_t *len)
{
    uint8_t *ret_val = NULL;
    app_env_t *env = ble_app_get_env();
    *len = 0;
    switch (idx)
    {
    case BLE_APP_CHAR_VALUE:
    {
        // Prepare data to remote device
        ret_val = (uint8_t *)&env->data.data;
        *len = 4;
        break;
    }
    default:
        break;
    }
    return ret_val;
}

// Hanlde read operation
uint8_t ble_app_gatts_set_cbk(uint8_t conn_idx, sibles_set_cbk_t *para)
{
    app_env_t *env = ble_app_get_env();
    switch (para->idx)
    {
    case BLE_APP_CHAR_VALUE:
    {
        // Store value that remote device writes
        uint32_t old_val = env->data.data;
        LOG_HEX("BLE RX", 16, para->value, para->len);
        if (para->len <= 4)
            memcpy(&env->data.data, para->value, para->len);
        LOG_I("Updated app value from:%d to:%d", old_val, env->data.data);
        if (env->data.data == 0x1111)
        {
            LOG_I("example of ble notification");
            ble_app_start_send_thread();
        }
        break;
    }
    case BLE_APP_CLIENT_CHAR_CONFIG_DESCRIPTOR:
    {
        env->data.is_config_on = *(para->value);
        LOG_I("CCCD %d", env->data.is_config_on);
        // Don't use periodic timer - button presses send notifications directly
        // if (env->data.is_config_on)
        //     rt_timer_start(env->time_handle);
        // else
        //     rt_timer_stop(env->time_handle);
        break;
    }
    default:
        break;
    }
    return 0;
}

static void ble_app_start_send_thread()
{
    rt_thread_t tid;
    tid = rt_thread_create("ble_send_example", ble_write_to_remote, NULL, 1024, RT_THREAD_PRIORITY_LOW, 10);
    rt_thread_startup(tid);

}

/**
 * 1. Example of use notification to write a large amount of data to remote.
 * 2. This write function should not call in original ble task, should put into a low priority
 * 3. sibles_write_value_with_rsp can also use if indication permission is enabled
 * 4. except using rt_thread_mdelay to wait and retry, can also write next message
 * after receiving SIBLES_WRITE_VALUE_RSP message
 * 5. may adjust delay times and retry times if data is more larger.
 */
static void ble_write_to_remote()
{
    app_env_t *env = ble_app_get_env();

    // we will have 20 sets of data
    int data_count = 20;
    int data_length = 10;

    // build up datas
    uint8_t raw_data[20][10] = {0};
    for (int i = 0; i < data_count; i++)
    {
        memset(raw_data[i], i, data_length);
    }
    int data_index = 0;

    while (data_count > 0)
    {
        // here is notify example
        sibles_value_t value;
        value.hdl = env->data.srv_handle;
        value.idx = BLE_APP_CHAR_VALUE;
        value.len = data_length;
        value.value = raw_data[data_index];

        int ret;
        ret = sibles_write_value(env->conn_idx, &value);

        if (ret == data_length)
        {
            // write success
            data_count--;
            data_index++;
        }
        else if (ret == 0)
        {
            // tx queue is full, wait and retry
            int retry = 20;
            while (retry > 0)
            {
                retry--;
                rt_thread_mdelay(50);
                ret = sibles_write_value(env->conn_idx, &value);
                if (ret == data_length)
                {
                    LOG_I("send retry success");
                    data_count--;
                    data_index++;
                    break;
                }
            }
        }
    }
}

static void ble_app_service_init(void)
{
    app_env_t *env = ble_app_get_env();
    BLE_GATT_SERVICE_INIT_128(svc, app_att_db, BLE_APP_ATT_NB,
                              BLE_GATT_SERVICE_PERM_NOAUTH | BLE_GATT_SERVICE_PERM_UUID_128 | BLE_GATT_SERVICE_PERM_MULTI_LINK,
                              app_svc_uuid);

    /* Reigster GATT service and related callback for next response. */
    env->data.srv_handle = sibles_register_svc_128(&svc);
    if (env->data.srv_handle)
        sibles_register_cbk(env->data.srv_handle, ble_app_gatts_get_cbk, ble_app_gatts_set_cbk);
}

void app_timeout_handler(void *parameter)
{
    app_env_t *env = ble_app_get_env();
    if (env->data.is_config_on)
    {
        sibles_value_t value;
        value.hdl = env->data.srv_handle;
        value.idx = BLE_APP_CHAR_VALUE;
        value.len = 4;
        value.value = (uint8_t *)&env->data.data;
        sibles_write_value(env->conn_idx, &value);
        // Don't restart timer - button presses are one-time events
        // rt_timer_start(env->time_handle);
    }
}

#ifndef NVDS_AUTO_UPDATE_MAC_ADDRESS_ENABLE
ble_common_update_type_t ble_request_public_address(bd_addr_t *addr)
{
    int ret = bt_mac_addr_generate_via_uid_v2(addr);

    if (ret != 0)
    {
        LOG_W("generate mac addres failed %d", ret);
        return BLE_UPDATE_NO_UPDATE;
    }

    return BLE_UPDATE_ONCE;
}
#endif // NVDS_AUTO_UPDATE_MAC_ADDRESS_ENABLE

/* Button monitoring thread */
static void button_monitor_thread_entry(void *parameter)
{
    rt_kprintf("Button monitoring thread started, pin: %d\n", BUTTON_PIN);
    
    // Try different pin modes if INPUT_PULLUP doesn't work
    rt_pin_mode(BUTTON_PIN, PIN_MODE_INPUT_PULLUP);
    // Alternative: rt_pin_mode(BUTTON_PIN, PIN_MODE_INPUT);
    
    uint8_t last_state = rt_pin_read(BUTTON_PIN);  // Read initial state
    rt_kprintf("Initial button state: %d\n", last_state);
    
    while (1)
    {
        uint8_t current_state = rt_pin_read(BUTTON_PIN);
        
        // Debug: print state changes
        if (current_state != last_state)
        {
            rt_kprintf("Button state changed: %d -> %d\n", last_state, current_state);
        }
        
        // Detect button press (transition from high to low for pull-up, or low to high for pull-down)
        if (last_state == 1 && current_state == 0)  // For pull-up configuration
        {
            rt_thread_mdelay(50);  // Debounce delay
            current_state = rt_pin_read(BUTTON_PIN);
            
            if (current_state == 0)  // Confirm button still pressed
            {
                button_press_callback();
            }
        }
        
        last_state = current_state;
        rt_thread_mdelay(100);  // Poll every 100ms for debugging
    }
}

/* Initialize button component */
static void button_init(void)
{
    button_thread = rt_thread_create("button",
                                     button_monitor_thread_entry,
                                     RT_NULL,
                                     1024,
                                     15,
                                     10);
    
    if (button_thread != RT_NULL)
    {
        rt_thread_startup(button_thread);
        LOG_I("Button monitoring thread started");
    }
    else
    {
        LOG_E("Failed to create button thread");
    }
}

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
    
    /* Right side - removed chip and icon buttons for cleaner UI */
    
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
    
    /* Bottom-right: Home (Red with glow) */
    create_styled_btn(parent, LV_SYMBOL_HOME, center_x + 93, center_y + 93, 75, 75, COLOR_DANGER, true, true);
    
    /* Icon button 2 - Menu list */
    lv_obj_t *icon_btn2 = create_styled_btn(top_bar, "\xEF\x83\x89", 330, 12, 40, 40, lv_color_hex(0x1a1f2b), true, false);
    lv_obj_set_user_data(icon_btn2, (void *)"Remotes");
    lv_obj_add_event_cb(icon_btn2, btn_event_handler, LV_EVENT_CLICKED, NULL);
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

static void ble_app_update_conn_param(uint8_t conn_idx, uint16_t inv_max, uint16_t inv_min, uint16_t timeout)
{
    ble_gap_update_conn_param(BLE_GAP_CREATE_UPDATE_CONN_PARA(conn_idx, inv_min, inv_max, 0, timeout));
}

int ble_app_event_handler(uint16_t event_id, uint8_t *data, uint16_t len, uint32_t context)
{
    app_env_t *env = ble_app_get_env();
    switch (event_id)
    {
    case BLE_POWER_ON_IND:
    {
        /* Handle in own thread to avoid conflict */
        if (env->mb_handle)
            rt_mb_send(env->mb_handle, BLE_POWER_ON_IND);
        break;
    }
    case BLE_GAP_CONNECTED_IND:
    {
        ble_gap_connect_ind_t *ind = (ble_gap_connect_ind_t *)data;
        env->conn_idx = ind->conn_idx;
        env->conn_para.conn_interval = ind->con_interval;
        env->conn_para.peer_addr_type = ind->peer_addr_type;
        env->conn_para.peer_addr = ind->peer_addr;
        if (ind->role == 0)
            LOG_E("Peripheral should be slave!!!");

        LOG_I("Peer device(%x-%x-%x-%x-%x-%x) connected", env->conn_para.peer_addr.addr[5],
              env->conn_para.peer_addr.addr[4],
              env->conn_para.peer_addr.addr[3],
              env->conn_para.peer_addr.addr[2],
              env->conn_para.peer_addr.addr[1],
              env->conn_para.peer_addr.addr[0]);
        break;
    }
    case BLE_GAP_UPDATE_CONN_PARAM_IND:
    {
        ble_gap_update_conn_param_ind_t *ind = (ble_gap_update_conn_param_ind_t *)data;
        env->conn_para.conn_interval = ind->con_interval;
        LOG_I("Updated connection interval :%d", ind->con_interval);
        break;
    }
    case SIBLES_MTU_EXCHANGE_IND:
    {
        /* Negotiated MTU. */
        sibles_mtu_exchange_ind_t *ind = (sibles_mtu_exchange_ind_t *)data;
        env->conn_para.mtu = ind->mtu;
        LOG_I("Exchanged MTU size: %d", ind->mtu);
        break;
    }
    case BLE_GAP_DISCONNECTED_IND:
    {
        ble_gap_disconnected_ind_t *ind = (ble_gap_disconnected_ind_t *)data;
        LOG_I("BLE_GAP_DISCONNECTED_IND(%d)", ind->reason);
        break;
    }
    case SIBLES_WRITE_VALUE_RSP:
    {
        sibles_write_value_rsp_t *rsp = (sibles_write_value_rsp_t *)data;
        LOG_I("SIBLES_WRITE_VALUE_RSP %d", rsp->result);
        break;
    }
    default:
        break;
    }
    return 0;
}
BLE_EVENT_REGISTER(ble_app_event_handler, NULL);

uint8_t ble_app_dis_enable()
{
    return 1;
}

int cmd_diss(int argc, char *argv[])
{
    app_env_t *env = ble_app_get_env();

    if (argc > 1)
    {
        if (strcmp(argv[1], "trc") == 0)
        {
            if (strcmp(argv[2], "mode") == 0)
            {
                uint8_t mode = atoi(argv[3]);
                uint32_t mask = atoi(argv[4]);
                sibles_set_trc_cfg(mode, mask);
            }
        }
        else if (0 == strcmp(argv[1], "conn"))
        {
            uint32_t interval;
            app_env_t *env = ble_app_get_env();

            interval = atoi(argv[2]);
            // value = argv * 1.25
            interval = interval * 100 / 125;
            ble_app_update_conn_param(env->conn_idx, interval, interval, 500);
        }
        else if (strcmp(argv[1], "adv_start") == 0)
        {
            sibles_advertising_start(g_app_advertising_context);
        }
        else if (strcmp(argv[1], "adv_stop") == 0)
        {
            sibles_advertising_stop(g_app_advertising_context);
        }
        else if (strcmp(argv[1], "adv_update") == 0)
        {
            // in this example, directly update main adv content will get memory capacity exceeded
            // run "cmd_diss bg_adv_del" delete background adv before update main adv.
            update_adv_content();
        }
        else if (strcmp(argv[1], "bg_adv_del") == 0)
        {
            if (env->is_bg_adv_on)
            {
                env->is_bg_adv_on = 0;
                sibles_advertising_stop(g_app_advertising_bg_context);
                sibles_advertising_delete(g_app_advertising_bg_context);
            }
        }
        else if (strcmp(argv[1], "gen_addr") == 0)
        {
            bd_addr_t addr;
            int ret;
            ret = bt_mac_addr_generate_via_uid_v2(&addr);
            LOG_D("ret %d", ret);
        }
    }

    return 0;
}

#ifdef RT_USING_FINSH
    MSH_CMD_EXPORT(cmd_diss, My device information service.);
#endif

#ifdef SF32LB52X_58
uint16_t g_em_offset[HAL_LCPU_CONFIG_EM_BUF_MAX_NUM] =
{
    0x178, 0x178, 0x740, 0x7A0, 0x810, 0x880, 0xA00, 0xBB0, 0xD48,
    0x133C, 0x13A4, 0x19BC, 0x21BC, 0x21BC, 0x21BC, 0x21BC, 0x21BC, 0x21BC,
    0x21BC, 0x21BC, 0x263C, 0x265C, 0x2734, 0x2784, 0x28D4, 0x28E8, 0x28FC,
    0x29EC, 0x29FC, 0x2BBC, 0x2BD8, 0x3BE8, 0x5804, 0x5804, 0x5804
};

void lcpu_rom_config(void)
{
    hal_lcpu_bluetooth_em_config_t em_offset;
    memcpy((void *)em_offset.em_buf, (void *)g_em_offset, HAL_LCPU_CONFIG_EM_BUF_MAX_NUM * 2);
    em_offset.is_valid = 1;
    HAL_LCPU_CONFIG_set(HAL_LCPU_CONFIG_BT_EM_BUF, &em_offset, sizeof(hal_lcpu_bluetooth_em_config_t));

    hal_lcpu_bluetooth_act_configt_t act_cfg;
    act_cfg.ble_max_act = 6;
    act_cfg.ble_max_iso = 0;
    act_cfg.ble_max_ral = 3;
    act_cfg.bt_max_acl = 7;
    act_cfg.bt_max_sco = 0;
    act_cfg.bit_valid = CO_BIT(0) | CO_BIT(1) | CO_BIT(2) | CO_BIT(3) | CO_BIT(4);
    HAL_LCPU_CONFIG_set(HAL_LCPU_CONFIG_BT_ACT_CFG, &act_cfg, sizeof(hal_lcpu_bluetooth_act_configt_t));
}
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
    app_env_t *env = ble_app_get_env();
    env->mb_handle = rt_mb_create("app", 8, RT_IPC_FLAG_FIFO);
    
    /* Initialize button component */
    button_init();
    
    sifli_ble_enable();
    env->time_handle  = rt_timer_create("app", app_timeout_handler,  NULL,
                                        rt_tick_from_millisecond(BLE_APP_TIMEOUT_INTERVAL), RT_TIMER_FLAG_SOFT_TIMER);
#if defined(BT_FINSH) && defined(SF32LB52X_58)
    bt_interface_acl_accept_role_set(0);
    bt_interface_set_linkpolicy(1, 1);
#endif

    /* init littlevGL */
    ret = littlevgl2rtt_init("lcd");
    if (ret != RT_EOK)
    {
        return ret;
    }
    
    /* CRITICAL: Initialize LVGL data pool */
    lv_ex_data_pool_init();
    
    /* Create the TV remote UI */
    create_remote_ui();

    while (1)
    {
        uint32_t value;
        if (rt_mb_recv(env->mb_handle, (rt_uint32_t *)&value, 0) == RT_EOK)
        {
            if (value == BLE_POWER_ON_IND)
            {
                if (!env->is_power_on)
                {
                    env->is_power_on = 1;
                    env->conn_para.mtu = 23; /* Default value. */
                    ble_app_service_init();

                    /* First enable connectable adv then enable non-connectable. */
                    ble_app_advertising_start();
                    // ble_app_ext_advertising_start();
                    LOG_I("receive BLE power on!\r\n");
                }
            }
        }

        ms = lv_task_handler();
        rt_thread_mdelay(ms);
    }
    return RT_EOK;
}
