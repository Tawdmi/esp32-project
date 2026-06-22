#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "config_manager.h"
#include <Arduino.h>

void beginWiFi(const ConfigData& config);
void handleWiFiReconnect(const ConfigData& config);
bool isWiFiConnected();
void setupNtpTime();

#endif