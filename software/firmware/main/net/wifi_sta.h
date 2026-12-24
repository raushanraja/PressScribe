#pragma once

int wifi_sta_start(const char *ssid, const char *pass);
int wifi_sta_wait_connected(int timeout_ms);
void wifi_sta_keep_awake(void);
