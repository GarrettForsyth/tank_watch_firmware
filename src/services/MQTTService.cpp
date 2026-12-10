#include "MQTTService.h"
#include "sensors/SensorValue.h"
#include "config.h"
#include <Arduino.h>
#include <esp_mac.h>

MQTTService::MQTTService(): mqttClient(wifiClient) {}

void MQTTService::begin() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);  // let the driver retry as well

    // Read the station MAC from eFuse. WiFi.macAddress() returns all zeros on
    // Arduino-ESP32 3.x until the Wi-Fi driver has started.
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(deviceId, sizeof(deviceId), "%02X%02X%02X%02X%02X%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    // Set the base topic string using the device id
    snprintf(
        topicBase,
        sizeof(topicBase),
        "tankwatch/%s/readings",
        deviceId
    );

    mqttClient.setServer(MQTT_BROKER_IP, MQTT_BROKER_PORT);
    mqttClient.setSocketTimeout(SOCKET_TIMEOUT_S);

    WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
    lastOnlineMs = millis();
}

void MQTTService::loop() {
    const uint32_t now = millis();

    // Log connection changes once, so the serial log shows when and why it went quiet.
    const bool wifiUp = WiFi.status() == WL_CONNECTED;
    if (wifiUp != wasWifiConnected) {
        if (wifiUp) Serial.printf("[MQTT] Wi-Fi connected, IP %s\n", WiFi.localIP().toString().c_str());
        else Serial.println("[MQTT] Wi-Fi disconnected");
        wasWifiConnected = wifiUp;
    }

    if (isOnline()) {
        lastOnlineMs = now;
        mqttClient.loop();
        return;
    }

    if (now - lastOnlineMs >= OFFLINE_RESTART_MS) {
        Serial.println("Offline for 10 minutes; restarting.");
        ESP.restart();
    }

    if (WiFi.status() != WL_CONNECTED) {
        if (now - lastWifiAttemptMs >= WIFI_RETRY_MS) {
            lastWifiAttemptMs = now;
            Serial.printf("Wi-Fi down (status %d); reconnecting...\n", WiFi.status());
            WiFi.disconnect();
            WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
        }
        return;
    }

    // If Wi-Fi is connected but MQTT is not, attempt to reconnect to the broker
    if (now - lastMqttAttemptMs >= MQTT_RETRY_MS) {
        lastMqttAttemptMs = now;
        Serial.print("Connecting to MQTT broker...");
        if (mqttClient.connect(deviceId, MOSQUITTO_USERNAME, MOSQUITTO_PASSWORD)) {
            Serial.println(" connected");
        } else {
            Serial.printf(" failed, rc=%d\n", mqttClient.state());
        }
    }
}

bool MQTTService::publishReading(Sensor* sensor) {
    if (!isOnline()) return false;

    // Determine the topic to publish to
    char fullTopic[MAX_TOPIC_LENGTH];
    snprintf(
        fullTopic,
        sizeof(fullTopic),
        "%s/%s/%s/%s",
        topicBase,
        sensorTypeName(sensor->getType()),
        sensor->getModel(),
        sensor->getId()
    );

    char readingBuf[SensorValue::SENSOR_VALUE_SIZE] = { 0 };
    sensor->getReading().toString(readingBuf, sizeof(readingBuf));
    char payload[PAYLOAD_LENGTH];
    snprintf(
        payload,
        sizeof(payload),
        "{\"value\":%s}",
        readingBuf
    );
    if (!mqttClient.publish(fullTopic, payload)) {
        // PubSubClient returns false if the packet doesn't fit its buffer or the write fails.
        Serial.printf("[MQTT] publish failed (state %d): %s %s\n", mqttClient.state(), fullTopic, payload);
        return false;
    }
#if LOG_READINGS
    Serial.printf("[MQTT] -> %s %s\n", fullTopic, payload);
#endif
    return true;
}

bool MQTTService::isOnline() {
    return WiFi.status() == WL_CONNECTED && mqttClient.connected();
}