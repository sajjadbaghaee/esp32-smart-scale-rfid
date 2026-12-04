#pragma once

#include <Arduino.h>

namespace Config
{
// -----------------------------------------------------------------------------
// Product / backend defaults
// -----------------------------------------------------------------------------
constexpr char PRODUCT_NAME[] = "Smart Scale";
constexpr char DEFAULT_NODE_ID[] = "EXAMPLE-SCALE-01";
constexpr char DEFAULT_MQTT_HOST[] = "broker.example.invalid";
constexpr uint16_t DEFAULT_MQTT_PORT = 1883;
constexpr char DEFAULT_MQTT_PUBLISH_TOPIC[] = "sensors";
constexpr char DEFAULT_MQTT_SUBSCRIBE_TOPIC[] = "EXAMPLE-SCALE-01/Command";
constexpr uint8_t DEFAULT_MQTT_QOS = 2;
constexpr char WIFI_MANAGER_AP_PREFIX[] = "Smart-Scale-";

// Example sensor identifiers; replace with your own registered identifiers.
constexpr char ID_WEIGHT[] = "example-weight-sensor-id";
constexpr char ID_DIFFERENCE[] = "example-difference-sensor-id";
constexpr char ID_SIGNAL_STRENGTH[] = "example-signal-strength-sensor-id";
constexpr char ID_ALIVE[] = "example-alive-sensor-id";
constexpr char ID_PING[] = "example-ping-sensor-id";
constexpr char ID_RFID[] = "example-rfid-sensor-id";

// -----------------------------------------------------------------------------
// Hardware pins - preserved from Smart_Scale_VSC_v6
// -----------------------------------------------------------------------------
constexpr uint8_t RFID_D0_PIN = 16;
constexpr uint8_t RFID_D1_PIN = 17;
constexpr uint32_t RFID_FRAME_TIMEOUT_US = 30000;
constexpr uint32_t RFID_MIN_PULSE_SPACING_US = 900;
constexpr uint32_t RFID_SAME_CARD_GAP_MS = 2500;

// Serial diagnostics; zero disables periodic sample logging.
constexpr uint32_t CONSOLE_WEIGHT_INTERVAL_MS = 1000;
constexpr bool CONSOLE_MQTT_PAYLOAD = true;

constexpr uint8_t TARE_BUTTON_PIN = 15;
constexpr uint8_t FACTORY_RESET_PIN = 36;
constexpr int FACTORY_RESET_THRESHOLD = 500;
constexpr uint32_t FACTORY_RESET_CONFIRM_MS = 2000;

constexpr uint8_t LOADCELL1_DOUT_PIN = 39;
constexpr uint8_t LOADCELL1_SCK_PIN = 27;
constexpr uint8_t LOADCELL2_DOUT_PIN = 13;
constexpr uint8_t LOADCELL2_SCK_PIN = 26;

constexpr uint8_t LED_RED_PIN = 33;
constexpr uint8_t LED_GREEN_PIN = 25;
constexpr uint8_t LED_BLUE_PIN = 14;

// -----------------------------------------------------------------------------
// Scale defaults - preserved from v6 behavior, but now NVS configurable.
// -----------------------------------------------------------------------------
constexpr float DEFAULT_SCALE_FACTOR_1 = 45.2f;
constexpr float DEFAULT_SCALE_FACTOR_2 = 45.2f;
constexpr int DEFAULT_WEIGHT_CHANGE_THRESHOLD_G = 30;
constexpr int DEFAULT_PUBLISH_DIFFERENCE_THRESHOLD_G = 5;
constexpr int DEFAULT_ACTIVITY_BLINK_THRESHOLD_G = 30;
constexpr int DEFAULT_ZERO_CLAMP_G = 10;
constexpr int DEFAULT_STABILITY_TOLERANCE_G = 3;
constexpr uint8_t DEFAULT_HX711_SAMPLES = 10;
constexpr uint32_t SCALE_TASK_DELAY_MS = 50;
constexpr uint32_t TARE_DEBOUNCE_MS = 500;
constexpr uint32_t TARE_RELEASE_POLL_MS = 100;
constexpr uint32_t SCALE_STALE_AFTER_MS = 10000;

// -----------------------------------------------------------------------------
// MQTT implementation limits
// -----------------------------------------------------------------------------
constexpr uint8_t MAX_INFLIGHT_MESSAGES = 5;
constexpr size_t MAX_QUEUE_DEPTH = 100;
constexpr uint32_t WIFI_RECONNECT_INTERVAL_MS = 10000;
constexpr uint32_t MQTT_RECONNECT_INTERVAL_MS = 5000;
constexpr size_t MQTT_CA_CERT_MAX_LENGTH = 3500;
constexpr int MQTT_IN_BUFFER_SIZE = 1024;
constexpr int MQTT_OUT_BUFFER_SIZE = 4096;
constexpr uint32_t MQTT_TEST_TIMEOUT_MS = 5000;
constexpr uint32_t MQTT_TEST_MIN_FREE_HEAP_BYTES = 65536;
constexpr uint32_t MQTT_TEST_MIN_LARGEST_BLOCK_BYTES = 40960;
constexpr uint32_t MQTT_TEST_TCP_TIMEOUT_MS = 2500;

// -----------------------------------------------------------------------------
// Preferences / NVS
// -----------------------------------------------------------------------------
constexpr char NVS_NAMESPACE[] = "smartscale";
constexpr char LEGACY_WEIGHT_NAMESPACE[] = "my-app";
constexpr uint16_t SETTINGS_SCHEMA_VERSION = 1;

namespace NvsKey
{
constexpr char SCHEMA[] = "schema";
constexpr char WIFI_SSID[] = "wifi_ssid";
constexpr char WIFI_PASSWORD[] = "wifi_pass";
constexpr char LAST_IP[] = "last_ip";
constexpr char NODE_ID[] = "node_id";
constexpr char MQTT_HOST[] = "mqtt_host";
constexpr char MQTT_PORT[] = "mqtt_port";
constexpr char MQTT_PUBLISH[] = "mqtt_pub";
constexpr char MQTT_SUBSCRIBE[] = "mqtt_sub";
constexpr char MQTT_QOS[] = "mqtt_qos";
constexpr char MQTT_USERNAME[] = "mqtt_user";
constexpr char MQTT_PASSWORD[] = "mqtt_pass";
constexpr char MQTT_CLIENT_ID[] = "mqtt_client";
constexpr char MQTT_KEEPALIVE[] = "mqtt_keep";
constexpr char MQTT_CLEAN[] = "mqtt_clean";
constexpr char MQTT_RETAIN[] = "mqtt_retain";
constexpr char MQTT_TLS[] = "mqtt_tls";
constexpr char MQTT_CA[] = "mqtt_ca";
constexpr char ALIVE_INTERVAL[] = "alive_sec";
constexpr char SCALE_FACTOR_1[] = "scale_1";
constexpr char SCALE_FACTOR_2[] = "scale_2";
constexpr char CHANGE_THRESHOLD[] = "chg_thr";
constexpr char PUBLISH_THRESHOLD[] = "pub_thr";
constexpr char ACTIVITY_THRESHOLD[] = "act_thr";
constexpr char ZERO_CLAMP[] = "zero_clamp";
constexpr char STABILITY_TOL[] = "stable_tol";
constexpr char HX_SAMPLES[] = "hx_samples";
constexpr char RETAINED_WEIGHT[] = "ret_weight";
constexpr char ID_WEIGHT[] = "id_weight";
constexpr char ID_DIFFERENCE[] = "id_diff";
constexpr char ID_SIGNAL[] = "id_signal";
constexpr char ID_ALIVE[] = "id_alive";
constexpr char ID_PING[] = "id_ping";
constexpr char ID_RFID[] = "id_rfid";
constexpr char ADMIN_CREDENTIAL[] = "adm_cred";
constexpr char BOOT_COUNT[] = "boot_count";
constexpr char WDT_COUNT[] = "wdt_count";
constexpr char OTA_RESULT[] = "ota_result";
constexpr char OTA_SHA256[] = "ota_sha";
constexpr char OTA_TARGET[] = "ota_target";
} // namespace NvsKey

// -----------------------------------------------------------------------------
// Legacy v6 SPIFFS settings - migration only
// -----------------------------------------------------------------------------
namespace LegacyPath
{
constexpr char SSID[] = "/ssid.txt";
constexpr char PASSWORD[] = "/pass.txt";
constexpr char IP[] = "/ip.txt";
constexpr char ALIVE_INTERVAL[] = "/send_IamAlive_interval.txt";
} // namespace LegacyPath

// -----------------------------------------------------------------------------
// Timing / FreeRTOS / diagnostics
// -----------------------------------------------------------------------------
constexpr uint32_t DEFAULT_ALIVE_INTERVAL_SEC = 1800;
constexpr uint32_t TASK_STACK_SIZE = 10000;
constexpr uint8_t SCALE_TASK_PRIORITY = 3;
constexpr uint8_t SERVICE_TASK_PRIORITY = 2;
constexpr uint8_t RFID_TASK_PRIORITY = 4;
constexpr uint32_t MAGAZINE_SCAN_WINDOW_MS = 10000;
constexpr uint32_t MAGAZINE_IDENTIFY_TIMEOUT_MS = 3000;
constexpr uint8_t SCALE_TASK_CORE = 1;
constexpr uint8_t SERVICE_TASK_CORE = 0;
constexpr uint32_t SERVICE_TASK_DELAY_MS = 20;
constexpr uint32_t TASK_WATCHDOG_TIMEOUT_SEC = 15;

// -----------------------------------------------------------------------------
// LED status feedback - non-blocking service state machine
// -----------------------------------------------------------------------------
constexpr uint32_t LED_BLINK_INTERVAL_MS = 300;
constexpr uint8_t DATA_BLINK_CYCLES = 3;
constexpr uint8_t TARE_BLINK_CYCLES = 10;
} // namespace Config
