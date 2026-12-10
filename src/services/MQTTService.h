/**
 * Filename: MQTTService.h
 * Author: Garrett Forsyth
 * Date: May 2 2026
 * Description: This file contains declarations the MQTT Service.
 * 
 * This class is used to publish data to the mqtt server. It 
 * requires setup and for it's loop() method to be called
 * inside the main loop to maintain its connection.
 * 
 * Topic structure:
 *   Publish:   tankwatch/{deviceId}/readings/temperature/{sensorModel}
 *   Subscribe: tankwatch/{deviceId}/config  (deferred)
 */
#pragma once
#include <PubSubClient.h>
#include <WiFi.h>
#include  "./sensors/Sensor.h"
#define BASE_TOPIC_LENGTH 64
#define MAX_TOPIC_LENGTH 128
#define PAYLOAD_LENGTH 64
#define MAC_LENGTH 13 // Sanitized after removing ':'

class MQTTService {
public:
    /**
     * Set up the MQTT Service. The configuration
     * used is stored in [config.h].
     */
    MQTTService();

    /**
     * Connects to wifi.
     * To be called once in main setup.
     */
    void begin();

    /**
     * Maintains connection with the broker.
     * To be called within the main loop.
     */
    void loop();

    /**
     * Publish temperature data to the MQTT broker.
     * 
     * Parameters:
     * celsius: The temperature value in celsius.
     * sensorModel: The model name for the sensor reading.
     * sensorId: The sensor id for the sensor reading.
     */
    void publishTemperature(
        float celsius,
        const char* sensorModel,
        const char* sensorId
    );

    /**
     * Publish liquid detection status data to the MQTT broker.
     * 
     * Parameters:
     * status: 0x1 if liquid is detected; 0x0 otherwise
     * sensorModel: The model name for the sensor reading.
     * sensorId: The sensor id for the sensor reading.
     */
    void publishLiquidStatus(
        int status,
        const char* sensorModel,
        const char* sensorId
    );

    /**
     * Publish a sensor reading to the MQTT broker.
     * Returns false if offline or the publish failed (failures are logged).
     */ 
    bool publishReading(Sensor* sensor);

    /**
     * The device ID used in topics: the Wi-Fi MAC without colons.
     * Set in begin().
     */
    const char* getDeviceId() const { return deviceId; }

private:
    static constexpr uint32_t WIFI_RETRY_MS = 10000;
    static constexpr uint32_t MQTT_RETRY_MS = 5000;
    static constexpr uint32_t OFFLINE_RESTART_MS = 10UL * 60 * 1000; // Reboot after 10 minutes
    static constexpr uint32_t SOCKET_TIMEOUT_S = 5;

    uint32_t lastWifiAttemptMs = 0;
    uint32_t lastMqttAttemptMs = 0;
    uint32_t lastOnlineMs = 0;
    bool wasWifiConnected = false;

    WiFiClient wifiClient;
    PubSubClient mqttClient;
    char deviceId[MAC_LENGTH];
    char topicBase[BASE_TOPIC_LENGTH];

    bool isOnline();
};