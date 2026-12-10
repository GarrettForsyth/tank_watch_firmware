/**
 * Filename: main.cpp
 * Author: Garrett Forsyth
 * Date: May 1 2026
 * Description: 
 * This program initializes all sensors, then defers to their loop
 * implementation. When new data is read, it is published to the
 * MQTT server.
 */
#include "config.h"
#include <OneWire.h>
#include <DallasTemperature.h>
#include "sensors/DS18B20.h"
#include "sensors/Cqrsenyw001.h"
#include "sensors/Cqrsentds01.h"
#include "sensors/Ph4502c.h"
#include "services/MQTTService.h"
#include "services/SensorBroker.h"
#include <WiFi.h>
#include <esp_task_wdt.h>

Sensor* sensors[] = {
  new DS18B20(DS18B20_GPIO_PIN),
  new Cqrsenyw001(CQRSENYW001_GPIO_PIN),
  new Cqrsentds01(CQRSENTDS01_GPIO_PIN),
  new Ph4502c(PH4502C_GPIO_PIN)
};
MQTTService mqttService = MQTTService();

void setup(void) {
  Serial.begin(9600);

  const esp_task_wdt_config_t wdtConfig = {
    .timeout_ms = 30000,    // reset if loop() hasn't come round in 30 s
    .idle_core_mask = 0,    // don't also watch the idle tasks
    .trigger_panic = true,  // panic -> reboot, with a backtrace on serial
  };
  if (esp_task_wdt_reconfigure(&wdtConfig) != ESP_OK) {
    Serial.println("WDT reconfigure failed");
  }
  enableLoopWDT();          // watch the loop task; the core feeds it before every loop()

  for (Sensor* sensor : sensors) {
    sensor->begin();
  }
  mqttService.begin();

  // Everything the server needs to register this board: the device ID (MAC
  // without colons) and each sensor's ID. A different board has a different
  // MAC, and sensor IDs are generated per board and stored in its NVS.
  Serial.printf("[setup] device ID: %s\n", mqttService.getDeviceId());
  for (Sensor* sensor : sensors) {
    Serial.printf("[setup] sensor %s %s: ID %s\n",
                  sensorTypeName(sensor->getType()), sensor->getModel(), sensor->getId());
  }
}

void loop(void) {
  for (Sensor* sensor : sensors) {
    // Skip error readings (ex/ a disconnected probe) so they never reach the
    // broker or other sensors (TDS uses the latest temperature).
    if (!sensor->loop()) continue;

    if (!sensor->hasValidReading()) {
      // The sensor logs its own reason (ex/ DS18B20 "no response").
      continue;
    }

    SensorBroker::getInstance().publish(
      sensor->getType(),
      sensor->getId(),
      sensor->getReading()
    );
    const bool sent = mqttService.publishReading(sensor);

#if LOG_READINGS
    char value[SensorValue::SENSOR_VALUE_SIZE] = { 0 };
    sensor->getReading().toString(value, sizeof(value));
    Serial.printf("[reading] %s %s: %s%s\n",
                  sensorTypeName(sensor->getType()), sensor->getModel(), value,
                  sent ? "" : "  (not sent: MQTT offline)");
#endif
  }

  mqttService.loop();
}