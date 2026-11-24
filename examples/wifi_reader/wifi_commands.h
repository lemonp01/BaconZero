#pragma once
#include "baconzero/command_extension.h"
typedef struct {char ssid[33];int rssi_dbm;unsigned channel;} WifiNetwork;
/* Implement using an external Wi-Fi module. Honor timeout, capacity and count. */
typedef struct {
 void *context;
 Result (*scan)(void*,WifiNetwork*,size_t capacity,size_t *count,uint32_t timeout_ms);
} WifiScanner;
typedef struct {WifiScanner scanner;} WifiCommands;
CommandExtension wifi_commands(WifiCommands *state,WifiScanner scanner);
