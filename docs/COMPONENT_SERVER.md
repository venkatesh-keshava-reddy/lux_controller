# Controller HTTP Server Implementation Plan

## Component: `controller_server`

**Location:** `components/controller_server/`

**Purpose:** HTTP API server for remote control and telemetry access.

## API (Already Defined)

```c
esp_err_t controller_server_start(void);
```

## HTTP API Endpoints

### 1. GET `/status` - Get Telemetry

**Purpose:** Query current controller state (lux, duty, mode, status).

**Request:** None (GET)

**Response (JSON):**
```json
{
  "name": "Controller-ABC123",
  "lux": 12345.6,
  "duty": 0.75,
  "target_lux": 15000.0,
  "mode": "auto",
  "status": "OK",
  "fault": false,
  "timestamp": 123456
}
```

**Fields:**
- `name` (string): Device name from config
- `lux` (float): Current lux reading from sensor
- `duty` (float): Current PWM duty cycle (0.0-1.0)
- `target_lux` (float): Target lux setpoint (0 if in manual mode)
- `mode` (string): "manual" or "auto"
- `status` (string): "OK", "SENSOR_FAULT", "ERROR"
- `fault` (bool): True if sensor is faulted
- `timestamp` (uint32): Milliseconds since boot

**HTTP Status:**
- 200 OK: Success

---

### 2. POST `/pwm` - Set PWM Duty (Manual Mode)

**Purpose:** Set PWM duty cycle directly. Switches to manual mode.

**Request (JSON):**
```json
{
  "duty": 0.5
}
```

**Fields:**
- `duty` (float): Desired duty cycle (0.0-1.0)

**Response (JSON):**
```json
{
  "ok": true
}
```

**Error Response (with validation range):**
```json
{
  "ok": false,
  "error": "Invalid duty value (must be between 0.0 and 1.0)"
}
```

**Note:** Error messages always include the valid range to help API consumers.

**HTTP Status:**
- 200 OK: Success
- 400 Bad Request: Invalid JSON or out-of-range duty
- 500 Internal Error: PWM service failure

---

### 3. POST `/target` - Set Target Lux (Auto Mode)

**Purpose:** Set target lux for closed-loop control. Switches to auto mode.

**Request (JSON):**
```json
{
  "lux": 15000
}
```

**Fields:**
- `lux` (float): Target lux value

**Response (JSON):**
```json
{
  "ok": true
}
```

**Error Response:**
```json
{
  "ok": false,
  "error": "Invalid lux value (must be >= 0.0)"
}
```

**Or if sensor is faulted:**
```json
{
  "ok": false,
  "error": "Sensor is faulted, cannot enable auto mode"
}
```

**HTTP Status:**
- 200 OK: Success
- 400 Bad Request: Invalid JSON or negative lux
- 503 Service Unavailable: Sensor faulted

---

### 4. POST `/mode` - Set Control Mode

**Purpose:** Switch between manual and auto modes without changing setpoints.

**Request (JSON):**
```json
{
  "mode": "manual"
}
```

**Fields:**
- `mode` (string): "manual" or "auto"

**Response (JSON):**
```json
{
  "ok": true
}
```

**Error Response:**
```json
{
  "ok": false,
  "error": "Cannot enable auto mode: sensor faulted"
}
```

**HTTP Status:**
- 200 OK: Success
- 400 Bad Request: Invalid mode string
- 503 Service Unavailable: Cannot enable auto (sensor fault)

---

### 5. GET `/config` - Get Configuration

**Purpose:** Retrieve current configuration (read-only for PoC).

**Request:** None (GET)

**Response (JSON):**
```json
{
  "device_name": "Controller-ABC123",
  "http_port": 8080,
  "udp_port": 8888,
  "pwm": {
    "gpio": 10,
    "freq_hz": 5000,
    "resolution_bits": 10,
    "min_duty": 0,
    "max_duty": 100
  },
  "rs485": {
    "uart": 1,
    "tx_pin": 17,
    "rx_pin": 18,
    "de_pin": 19,
    "baud": 9600,
    "address": 1
  },
  "sensor": {
    "read_interval_ms": 200
  },
  "control_loop": {
    "kp": 1.0,
    "update_ms": 200
  }
}
```

**HTTP Status:**
- 200 OK: Success

---

### 6. POST `/config` - Update Configuration (Future)

**Purpose:** Update configuration parameters (optional for PoC).

**Request (JSON):**
```json
{
  "device_name": "NewName",
  "pwm": {
    "max_duty": 90
  }
}
```

**Response (JSON):**
```json
{
  "ok": true,
  "restart_required": true
}
```

**Note:** Most config changes require restart to take effect.

**HTTP Status:**
- 200 OK: Success
- 400 Bad Request: Invalid config value

---

## Configuration

### Config Store Keys (Namespace: "cfg")
- `ctrl/api_port`: HTTP API port (default: 8080)

## Implementation Details

### Internal State

```c
typedef struct {
    httpd_handle_t server;
    float current_duty;
    float current_lux;
    float target_lux;
    bool auto_mode;
    bool sensor_fault;
    char device_name[32];
} server_state_t;

static server_state_t s_server_state;
```

### Initialization (`controller_server_start`)

1. **Load configuration:**
   ```c
   uint32_t port = 8080;
   config_store_get_u32("cfg", "ctrl/api_port", &port);

   char name[32] = "Controller-000000";
   config_store_get_str("cfg", "ctrl/name", name, sizeof(name));
   strncpy(s_server_state.device_name, name, sizeof(s_server_state.device_name));
   ```

2. **Initialize state:**
   ```c
   s_server_state.server = NULL;
   s_server_state.auto_mode = false;
   s_server_state.target_lux = 0.0f;
   s_server_state.sensor_fault = false;
   ```

3. **Configure HTTP server:**
   ```c
   httpd_config_t config = HTTPD_DEFAULT_CONFIG();
   config.server_port = port;
   config.max_uri_handlers = 8;
   config.stack_size = 8192;
   ```

4. **Start HTTP server:**
   ```c
   esp_err_t err = httpd_start(&s_server_state.server, &config);
   if (err != ESP_OK) {
       ESP_LOGE(TAG, "Failed to start HTTP server: %d", err);
       return err;
   }
   ```

5. **Register URI handlers:**
   ```c
   httpd_uri_t status_uri = {
       .uri = "/status",
       .method = HTTP_GET,
       .handler = handle_status_get,
       .user_ctx = NULL
   };
   httpd_register_uri_handler(s_server_state.server, &status_uri);

   httpd_uri_t pwm_uri = {
       .uri = "/pwm",
       .method = HTTP_POST,
       .handler = handle_pwm_post,
       .user_ctx = NULL
   };
   httpd_register_uri_handler(s_server_state.server, &pwm_uri);

   // Register /target, /mode, /config handlers similarly...
   ```

6. **Log startup:**
   ```c
   ESP_LOGI(TAG, "HTTP server started on port %d", port);
   ```

7. **Return ESP_OK**

### Handler: GET `/status`

```c
static esp_err_t handle_status_get(httpd_req_t *req) {
    // Read current sensor value
    float lux = 0.0f;
    lux_sensor_dfrobot_read(&lux);

    // Read current PWM duty
    float duty = pwm_service_get_duty();

    // Check sensor fault status
    bool fault = lux_sensor_dfrobot_is_faulted();

    // Build JSON response
    char json[512];
    snprintf(json, sizeof(json),
        "{"
        "\"name\":\"%s\","
        "\"lux\":%.1f,"
        "\"duty\":%.3f,"
        "\"target_lux\":%.1f,"
        "\"mode\":\"%s\","
        "\"status\":\"%s\","
        "\"fault\":%s,"
        "\"timestamp\":%lu"
        "}",
        s_server_state.device_name,
        lux,
        duty,
        s_server_state.target_lux,
        s_server_state.auto_mode ? "auto" : "manual",
        fault ? "SENSOR_FAULT" : "OK",
        fault ? "true" : "false",
        (unsigned long)(esp_timer_get_time() / 1000)
    );

    // Set response headers
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    // Send response
    return httpd_resp_send(req, json, strlen(json));
}
```

### Handler: POST `/pwm`

```c
static esp_err_t handle_pwm_post(httpd_req_t *req) {
    char buf[128];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "No data");
    }
    buf[ret] = '\0';

    // Parse JSON (use cJSON library)
    cJSON *root = cJSON_Parse(buf);
    if (!root) {
        return send_error(req, 400, "Invalid JSON");
    }

    cJSON *duty_obj = cJSON_GetObjectItem(root, "duty");
    if (!duty_obj || !cJSON_IsNumber(duty_obj)) {
        cJSON_Delete(root);
        return send_error(req, 400, "Missing or invalid 'duty' field");
    }

    float duty = (float)duty_obj->valuedouble;
    cJSON_Delete(root);

    // Validate duty range
    if (duty < 0.0f || duty > 1.0f) {
        return send_error(req, 400, "Invalid duty value (must be between 0.0 and 1.0)");
    }

    // Switch to manual mode
    s_server_state.auto_mode = false;

    // Set PWM duty
    esp_err_t err = pwm_service_set_duty(duty);
    if (err != ESP_OK) {
        return send_error(req, 500, "PWM service error");
    }

    // Send success response
    return send_ok(req);
}
```

### Handler: POST `/target`

```c
static esp_err_t handle_target_post(httpd_req_t *req) {
    char buf[128];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "No data");
    }
    buf[ret] = '\0';

    // Parse JSON
    cJSON *root = cJSON_Parse(buf);
    if (!root) {
        return send_error(req, 400, "Invalid JSON");
    }

    cJSON *lux_obj = cJSON_GetObjectItem(root, "lux");
    if (!lux_obj || !cJSON_IsNumber(lux_obj)) {
        cJSON_Delete(root);
        return send_error(req, 400, "Missing or invalid 'lux' field");
    }

    float lux = (float)lux_obj->valuedouble;
    cJSON_Delete(root);

    // Validate lux value
    if (lux < 0.0f) {
        return send_error(req, 400, "Invalid lux value (must be >= 0.0)");
    }

    // Check sensor health
    if (lux_sensor_dfrobot_is_faulted()) {
        return send_error(req, 503, "Sensor is faulted, cannot enable auto mode");
    }

    // Switch to auto mode
    s_server_state.auto_mode = true;
    s_server_state.target_lux = lux;

    // Persist target lux
    config_store_set_u32("cfg", "loop/target_lux", (uint32_t)lux);

    // Send success response
    return send_ok(req);
}
```

### Helper Functions

```c
static esp_err_t send_ok(httpd_req_t *req) {
    const char *json = "{\"ok\":true}";
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    return httpd_resp_send(req, json, strlen(json));
}

static esp_err_t send_error(httpd_req_t *req, int code, const char *msg) {
    char json[256];
    snprintf(json, sizeof(json), "{\"ok\":false,\"error\":\"%s\"}", msg);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_status(req, code == 400 ? "400 Bad Request" :
                              code == 503 ? "503 Service Unavailable" :
                              "500 Internal Server Error");
    return httpd_resp_send(req, json, strlen(json));
}
```

### Control Loop Integration

The control loop task (separate from HTTP server) runs periodically:

```c
static void control_loop_task(void *arg) {
    uint32_t update_ms = 200;
    config_store_get_u32("cfg", "loop/update_ms", &update_ms);

    while (1) {
        if (s_server_state.auto_mode) {
            // Read current lux
            float measured_lux = 0.0f;
            lux_sensor_dfrobot_read(&measured_lux);

            // Update PWM based on target
            pwm_service_update_from_target(s_server_state.target_lux, measured_lux);
        }

        vTaskDelay(pdMS_TO_TICKS(update_ms));
    }
}
```

Start task in `controller_server_start()`:
```c
xTaskCreate(control_loop_task, "ctrl_loop", 4096, NULL, 5, NULL);
```

**Watchdog Registration:**
- Control loop task should register with `wdt_mgr` with 500ms timeout
- Sensor read operations have 1000ms timeout (registered separately)
- HTTP server tasks do NOT register (ESP-IDF manages these, not blocking)

## CORS Support

All endpoints include CORS header for web-based Calibrator:
```c
httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
```

## Error Handling

- **Invalid JSON:** 400 Bad Request
- **Out-of-range values:** 400 Bad Request
- **Sensor fault (auto mode):** 503 Service Unavailable
- **Internal errors:** 500 Internal Server Error

## Testing

### Manual Tests (curl)
```bash
# Get status
curl http://192.168.1.100:8080/status

# Set PWM to 50%
curl -X POST http://192.168.1.100:8080/pwm -H "Content-Type: application/json" -d '{"duty":0.5}'

# Set target lux
curl -X POST http://192.168.1.100:8080/target -H "Content-Type: application/json" -d '{"lux":15000}'
```

### Integration Tests
- Test with actual Calibrator client
- Verify CORS headers
- Test error conditions (invalid JSON, sensor fault)

## Dependencies

- ESP-IDF components: `esp_http_server`, `cJSON`
- Framework components: `config_store`
- Project components: `pwm_service`, `lux_sensor_dfrobot`

## Notes

- **Thread safety:** HTTP server runs handlers in separate tasks; use mutex if accessing shared state
- **JSON parsing:** Use cJSON (included in ESP-IDF)
- **Buffer sizes:** 512 bytes sufficient for JSON responses
- **Timeout:** HTTP server has default timeout (30s)

## Future Enhancements

- Add WebSocket support for real-time telemetry streaming
- Implement authentication (Bearer token)
- Add `/config` POST handler for runtime config updates
- Add `/restart` endpoint for remote reboot
- Add `/calibration` endpoint for storing calibration curves
