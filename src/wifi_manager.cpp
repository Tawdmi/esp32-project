#include "wifi_manager.h"
#include <WiFi.h>
#include <time.h>

static unsigned long lastWiFiAttempt = 0;
static const unsigned long WIFI_RETRY_INTERVAL = 10000; // 10 giây
static bool ntpConfigured = false;

void setupNtpTime() {
    if (ntpConfigured) {
        return;
    }

    // GMT+7 Việt Nam, không DST
    configTime(
        7 * 3600,
        0,
        "vn.pool.ntp.org",
        "pool.ntp.org",
        "time.google.com"
    );

    ntpConfigured = true;
    Serial.println("NTP configured: GMT+7, vn.pool.ntp.org, pool.ntp.org, time.google.com");
}

void beginWiFi(const ConfigData& config) {
    Serial.println("Starting WiFi in non-blocking mode...");
    Serial.printf("SSID: %s\n", config.ssid);

    WiFi.mode(WIFI_STA);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(true);

    WiFi.begin(config.ssid, config.password);
    lastWiFiAttempt = millis();
}

void handleWiFiReconnect(const ConfigData& config) {
    if (WiFi.status() == WL_CONNECTED) {
        setupNtpTime();
        return;
    }

    unsigned long now = millis();

    if (now - lastWiFiAttempt < WIFI_RETRY_INTERVAL) {
        return;
    }

    lastWiFiAttempt = now;

    Serial.println("WiFi disconnected, reconnecting non-blocking...");
    WiFi.disconnect(false);
    WiFi.begin(config.ssid, config.password);
}

bool isWiFiConnected() {
    return WiFi.status() == WL_CONNECTED;
}