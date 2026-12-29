#pragma once
#include "plat.h"
#define APP_NAME "RAMBLE"
#define APP_BLOCK 256u
#define APP_SPLASH
#define APP_BATTERY_RAW
#define APP_SYSEX
#define APP_USB_ROUTE
#define APP_USB_STATS
int app_sysex(const uint8_t *,uint32_t);
#define APP_CANVAS_PX (240u * 64u)
#if FM1B_BLE
#define APP_BLE_STORE
int app_ble_load(struct plat_ble_rec *);
int app_ble_save(const struct plat_ble_rec *);
#endif
enum { OBJ_SONG, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xDA000u,0xDC000u}
#if FM1B_WIFI_OWN
#define APP_WIFI_STORE
uint8_t *app_wifi_store(void);
void app_wifi_store_dirty(void);
#endif
void app_init(void);
void app_ui_init(void);
void app_splash(void);
void app_frame(void);
void app_input_only(void);
void app_render(int32_t *,uint32_t,uint32_t);
void app_panic(void);
