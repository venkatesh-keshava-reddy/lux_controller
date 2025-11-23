# Controller PoC Testing Plan

## Overview

This document outlines comprehensive testing procedures for the Controller PoC, organized by implementation phase and test type.

---

## Test Types

### 1. Unit Tests
Individual component functionality in isolation

### 2. Integration Tests
Component interactions and data flow

### 3. System Tests
End-to-end scenarios with real hardware

### 4. Regression Tests
Verify fixes don't break existing functionality

---

## Phase 1: RS-485 Driver + Sensor

### Unit Tests

#### Modbus CRC-16 Calculation
```c
void test_modbus_crc16(void) {
    // Test vector from Modbus spec
    uint8_t data[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x02};
    uint16_t expected_crc = 0xC40B;  // Known good CRC
    uint16_t actual_crc = modbus_crc16(data, 6);
    TEST_ASSERT_EQUAL_HEX16(expected_crc, actual_crc);
}
```

#### Frame Building
```c
void test_build_read_request(void) {
    uint8_t frame[8];
    build_read_lux_request(0x01, frame);

    TEST_ASSERT_EQUAL_UINT8(0x01, frame[0]); // Address
    TEST_ASSERT_EQUAL_UINT8(0x03, frame[1]); // Function code
    TEST_ASSERT_EQUAL_UINT8(0x00, frame[2]); // Reg high
    TEST_ASSERT_EQUAL_UINT8(0x00, frame[3]); // Reg low
    TEST_ASSERT_EQUAL_UINT8(0x00, frame[4]); // Length high
    TEST_ASSERT_EQUAL_UINT8(0x02, frame[5]); // Length low
    // CRC bytes [6], [7] validated separately
}
```

### Integration Tests

#### RS-485 Communication
1. **Loopback Test:**
   - Short TX to RX on ESP32
   - Send frame via `rs485_drv_send()`
   - Receive via `rs485_drv_recv()`
   - Verify data matches

2. **DE/RE Control:**
   - Monitor DE/RE GPIO with logic analyzer
   - Verify HIGH during TX
   - Verify LOW during RX
   - Check 2ms settling time

#### Sensor Communication
1. **Read Lux Value:**
   - Connect DFrobot sensor
   - Call `lux_sensor_dfrobot_read()`
   - Verify lux value is reasonable (0-200,000)
   - Compare with handheld lux meter

2. **CRC Validation:**
   - Read sensor 100 times
   - Log any CRC errors
   - Should be 0% error rate

3. **Fault Detection:**
   - Disconnect sensor power
   - Verify fault flag sets after 3 failures
   - Reconnect power
   - Verify fault clears on successful read

### System Tests

#### Hardware Setup
```
ESP32-S3 GPIO 17 (TX) → MAX485 DI
ESP32-S3 GPIO 18 (RX) → MAX485 RO
ESP32-S3 GPIO 19 (DE/RE) → MAX485 DE and RE
MAX485 A → DFrobot Sensor A
MAX485 B → DFrobot Sensor B
GND common
Sensor: 12V DC power
```

#### Test Procedure
1. Power on controller and sensor
2. Monitor serial console for logs
3. Verify sensor initialization succeeds
4. Verify lux readings every 200ms
5. Cover sensor → verify lux drops
6. Shine light → verify lux increases

#### Expected Results
- Lux readings: 0-200,000 range
- Update rate: ~200ms (5 Hz)
- CRC errors: 0%
- Fault count: 0

---

## Phase 2: PWM Service

### Unit Tests

#### Duty Clamping
```c
void test_duty_clamping(void) {
    pwm_service_set_limits(0.1f, 0.9f);  // 10%-90%

    pwm_service_set_duty(0.05f);  // Below min
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.1f, pwm_service_get_duty());

    pwm_service_set_duty(0.95f);  // Above max
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.9f, pwm_service_get_duty());

    pwm_service_set_duty(0.5f);   // Within range
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, pwm_service_get_duty());
}
```

#### Normalized to Raw Conversion
```c
void test_duty_conversion(void) {
    // 10-bit resolution: 0-1023
    // 0.0 → 0, 0.5 → 511, 1.0 → 1023

    uint32_t raw0 = duty_norm_to_raw(0.0f, 10);
    TEST_ASSERT_EQUAL_UINT32(0, raw0);

    uint32_t raw50 = duty_norm_to_raw(0.5f, 10);
    TEST_ASSERT_UINT32_WITHIN(1, 511, raw50);

    uint32_t raw100 = duty_norm_to_raw(1.0f, 10);
    TEST_ASSERT_EQUAL_UINT32(1023, raw100);
}
```

### Integration Tests

#### PWM Output Measurement
1. **Oscilloscope Verification:**
   - Connect scope to GPIO 10
   - Set duty to 0% → verify 0V DC
   - Set duty to 50% → verify 50% duty cycle
   - Set duty to 100% → verify 100% duty cycle (3.3V DC)
   - Measure frequency → should be 5000 Hz ±1%

2. **Smoothing Test:**
   - Set duty to 0%
   - Ramp to 100% with smoothing
   - Measure rise time with scope
   - Should be ~1 second (if fade time = 1000ms)

### System Tests

#### LED Driver Integration
1. Connect PWM output to LED driver input
2. Set duty to 0% → LEDs off
3. Set duty to 25% → LEDs dim
4. Set duty to 50% → LEDs medium
5. Set duty to 100% → LEDs full brightness
6. Verify smooth transitions (no flicker)

#### Test Procedure
```bash
# Via serial console or HTTP API
set_pwm 0.0    # Off
sleep 2
set_pwm 0.25   # 25%
sleep 2
set_pwm 0.5    # 50%
sleep 2
set_pwm 0.75   # 75%
sleep 2
set_pwm 1.0    # 100%
```

#### Expected Results
- Frequency: 5000 Hz ±1%
- Duty accuracy: ±1% (10-bit = 0.1% resolution)
- Smooth transitions (if fade enabled)
- No visual flicker

---

## Phase 3: HTTP API Server

### Unit Tests

#### JSON Parsing
```c
void test_parse_pwm_request(void) {
    const char* json = "{\"duty\":0.5}";
    float duty = 0.0f;
    esp_err_t err = parse_pwm_json(json, &duty);

    TEST_ASSERT_EQUAL(ESP_OK, err);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, duty);
}

void test_parse_invalid_json(void) {
    const char* json = "{duty:0.5}";  // Missing quotes
    float duty = 0.0f;
    esp_err_t err = parse_pwm_json(json, &duty);

    TEST_ASSERT_NOT_EQUAL(ESP_OK, err);
}
```

#### JSON Generation
```c
void test_build_status_response(void) {
    char buf[512];
    build_status_json(buf, sizeof(buf), 12345.6f, 0.75f, "auto", "OK");

    // Parse generated JSON
    cJSON* root = cJSON_Parse(buf);
    TEST_ASSERT_NOT_NULL(root);

    TEST_ASSERT_FLOAT_WITHIN(0.1f, 12345.6f, cJSON_GetObjectItem(root, "lux")->valuedouble);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.75f, cJSON_GetObjectItem(root, "duty")->valuedouble);

    cJSON_Delete(root);
}
```

### Integration Tests

#### HTTP Endpoints (curl)
```bash
# 1. Get Status
curl -v http://192.168.1.100:8080/status
# Expected: 200 OK, valid JSON

# 2. Set PWM (valid)
curl -X POST http://192.168.1.100:8080/pwm \
  -H "Content-Type: application/json" \
  -d '{"duty":0.5}'
# Expected: 200 OK, {"ok":true}

# 3. Set PWM (invalid duty)
curl -X POST http://192.168.1.100:8080/pwm \
  -H "Content-Type: application/json" \
  -d '{"duty":1.5}'
# Expected: 400 Bad Request, error message with range

# 4. Set PWM (invalid JSON)
curl -X POST http://192.168.1.100:8080/pwm \
  -H "Content-Type: application/json" \
  -d '{duty:0.5}'
# Expected: 400 Bad Request

# 5. Set Target (valid)
curl -X POST http://192.168.1.100:8080/target \
  -H "Content-Type: application/json" \
  -d '{"lux":15000}'
# Expected: 200 OK, {"ok":true}

# 6. Set Target (sensor faulted)
# (Disconnect sensor first)
curl -X POST http://192.168.1.100:8080/target \
  -H "Content-Type: application/json" \
  -d '{"lux":15000}'
# Expected: 503 Service Unavailable

# 7. Get Config
curl http://192.168.1.100:8080/config
# Expected: 200 OK, nested JSON with all config
```

#### CORS Verification
```bash
curl -v http://192.168.1.100:8080/status | grep "Access-Control-Allow-Origin"
# Expected: Access-Control-Allow-Origin: *
```

### System Tests

#### Concurrent Requests
```bash
# Hammer server with concurrent requests
for i in {1..100}; do
  curl -X POST http://192.168.1.100:8080/pwm \
    -H "Content-Type: application/json" \
    -d "{\"duty\":$(echo "scale=2; $i/100" | bc)}" &
done
wait

# Verify no crashes, all responses valid
```

#### Long-Running Stress Test
```python
import requests
import time
import random

URL = "http://192.168.1.100:8080"

for i in range(1000):
    duty = random.uniform(0.0, 1.0)
    resp = requests.post(f"{URL}/pwm", json={"duty": duty})
    assert resp.status_code == 200

    status = requests.get(f"{URL}/status").json()
    print(f"[{i}] Duty: {status['duty']:.2f}, Lux: {status['lux']:.1f}")

    time.sleep(0.1)

print("Stress test passed!")
```

---

## Phase 4: UDP Discovery

### Integration Tests

#### Discovery Request/Response
```bash
# Send UDP broadcast
echo '{"discover":"controller"}' | nc -u -b -w1 255.255.255.255 8888

# Expected response (JSON):
# {"role":"controller","name":"Controller-A1B2C3","ip":"192.168.1.100","port":8080,"udp_port":8888}
```

#### Rate Limiting
```bash
# Send 10 rapid requests
for i in {1..10}; do
  echo '{"discover":"controller"}' | nc -u -b -w0 255.255.255.255 8888 &
done

# Expected: Only 1-2 responses (rate limited to 1/second)
```

#### WiFi Disconnect Test
1. Disconnect WiFi
2. Send discovery broadcast
3. Expected: No response (WiFi not connected)
4. Reconnect WiFi
5. Send discovery broadcast
6. Expected: Valid response

### System Tests

#### Multiple Controllers
1. Start 3 controllers on same network
2. Send discovery broadcast
3. Verify all 3 respond with unique names and IPs
4. Verify each response is valid JSON

#### Python Discovery Client
```python
import socket
import json

def discover_controllers(timeout=5):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    sock.settimeout(timeout)

    request = json.dumps({"discover": "controller"})
    sock.sendto(request.encode(), ("255.255.255.255", 8888))

    controllers = []
    try:
        while True:
            data, addr = sock.recvfrom(1024)
            response = json.loads(data.decode())
            if response.get("role") == "controller":
                controllers.append(response)
    except socket.timeout:
        pass

    sock.close()
    return controllers

# Test
controllers = discover_controllers()
for ctrl in controllers:
    print(f"Found: {ctrl['name']} at {ctrl['ip']}:{ctrl['port']}")
```

---

## Phase 5: Config Persistence

### Unit Tests

#### Config Store Operations
```c
void test_config_store_u32(void) {
    const char* ns = "cfg";
    const char* key = "test_key";
    uint32_t value_in = 12345;
    uint32_t value_out = 0;

    TEST_ASSERT_EQUAL(ESP_OK, config_store_set_u32(ns, key, value_in));
    TEST_ASSERT_EQUAL(ESP_OK, config_store_get_u32(ns, key, &value_out));
    TEST_ASSERT_EQUAL_UINT32(value_in, value_out);

    config_store_erase_key(ns, key);
}

void test_config_store_defaults(void) {
    const char* ns = "cfg";
    const char* key = "pwm/gpio";
    uint32_t gpio = 0;

    // Erase key if exists
    config_store_erase_key(ns, key);

    // Set if missing
    config_store_set_if_missing_u32(ns, key, 10);
    config_store_get_u32(ns, key, &gpio);
    TEST_ASSERT_EQUAL_UINT32(10, gpio);

    // Try to set again (should not overwrite)
    config_store_set_if_missing_u32(ns, key, 99);
    config_store_get_u32(ns, key, &gpio);
    TEST_ASSERT_EQUAL_UINT32(10, gpio);  // Still 10

    config_store_erase_key(ns, key);
}
```

### Integration Tests

#### First Boot (Factory Defaults)
```bash
# Erase NVS
idf.py erase-flash
idf.py flash monitor

# Verify logs show:
# "Config key ctrl/name not found, using default"
# "Config key pwm/gpio not found, using default 10"
# etc.

# Verify GET /config returns defaults
curl http://192.168.1.100:8080/config | jq
```

#### Reboot Persistence
```bash
# Set target lux
curl -X POST http://192.168.1.100:8080/target \
  -H "Content-Type: application/json" \
  -d '{"lux":15000}'

# Reboot
# (Power cycle or reset button)

# After boot, verify target persists
curl http://192.168.1.100:8080/status | jq '.target_lux'
# Expected: 15000

# Verify mode persists
curl http://192.168.1.100:8080/status | jq '.mode'
# Expected: "auto"
```

#### Invalid Config Handling
```c
// Manually write invalid config to NVS
config_store_set_u32("cfg", "pwm/gpio", 999);  // Invalid GPIO

// Reboot
// Expected logs:
// "Invalid PWM GPIO 999, using default 10"

// Verify component uses default
uint32_t gpio = pwm_service_get_gpio();
TEST_ASSERT_EQUAL_UINT32(10, gpio);
```

### System Tests

#### Manual PWM Duty Does NOT Persist
1. Set manual mode
2. Set duty to 0.75
3. Verify `/status` shows `"duty":0.75`
4. Reboot
5. Verify `/status` shows `"duty":0.0` (reset to default)

#### Auto Mode Target DOES Persist
1. Set auto mode with target 10000
2. Wait for convergence
3. Reboot
4. Verify `/status` shows `"target_lux":10000` and `"mode":"auto"`
5. Verify control loop resumes automatically

---

## Phase 6: Closed-Loop Control

### Unit Tests

#### Deadband Logic
```c
void test_deadband(void) {
    float target = 10000.0f;
    float measured = 10030.0f;  // Within 50 lux deadband
    uint32_t deadband = 50;

    float error = fabsf(target - measured);
    TEST_ASSERT_TRUE(error < deadband);  // No adjustment needed

    measured = 10100.0f;  // Outside deadband
    error = fabsf(target - measured);
    TEST_ASSERT_FALSE(error < deadband);  // Adjustment required
}
```

#### Proportional Control Calculation
```c
void test_proportional_control(void) {
    float target = 10000.0f;
    float measured = 8000.0f;  // 2000 lux below target
    float kp = 1.0f;
    float current_duty = 0.5f;

    float error = target - measured;  // +2000
    float error_norm = error / 200000.0f;  // +0.01
    float duty_change = kp * error_norm;  // +0.01
    float new_duty = current_duty + duty_change;  // 0.51

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.51f, new_duty);
}
```

### Integration Tests

#### Control Loop Convergence
```bash
# Set target lux
curl -X POST http://192.168.1.100:8080/target \
  -H "Content-Type: application/json" \
  -d '{"lux":10000}'

# Monitor convergence
watch -n 1 'curl -s http://192.168.1.100:8080/status | jq ".lux, .duty, .target_lux"'

# Expected behavior:
# - Duty increases if lux < target
# - Duty decreases if lux > target
# - Settles within deadband (±50 lux)
# - No oscillation (stable)
```

#### Kp Tuning Test
```bash
# Test different Kp values
for kp in 100 500 1000 2000 5000; do
  # Set Kp (via NVS or future API)
  # Reboot to apply

  # Set target
  curl -X POST http://192.168.1.100:8080/target \
    -H "Content-Type: application/json" \
    -d '{"lux":10000}'

  # Measure settling time and overshoot
  # Log results
done

# Expected:
# - Low Kp (100-500): Slow convergence, no overshoot
# - Medium Kp (1000): Good balance
# - High Kp (2000-5000): Fast convergence, possible oscillation
```

### System Tests

#### Disturbance Rejection
1. Set target lux to 10000
2. Wait for convergence
3. Cover sensor (block light) → lux drops
4. Verify duty increases to compensate
5. Uncover sensor → lux increases
6. Verify duty decreases to restore target
7. Confirm settles back to target ±deadband

#### Light Source Changes
1. Set target lux to 10000
2. Turn on ambient lights → lux increases
3. Verify controller reduces PWM duty
4. Turn off ambient lights → lux decreases
5. Verify controller increases PWM duty
6. Confirm target maintained

---

## Phase 7: Polish & Reliability

### Integration Tests

#### PWM Smoothing
1. Set duty to 0%
2. Set duty to 100%
3. Measure rise time with oscilloscope
4. Expected: ~1 second ramp (if fade time = 1000ms)
5. Verify no sudden jumps

#### Sensor Fault Recovery
1. Power on with sensor connected
2. Verify lux readings valid
3. Disconnect sensor power
4. Wait 3 read cycles (600ms)
5. Verify fault flag set: `/status` shows `"fault":true`
6. Reconnect sensor power
7. Wait 1 read cycle (200ms)
8. Verify fault clears: `/status` shows `"fault":false`

#### Watchdog Protection
```c
// Simulate task hang
void test_watchdog_reset(void) {
    // In control loop task:
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));  // Hang for 10s (exceed 500ms timeout)
        // No wdt_mgr_checkin()
    }

    // Expected: Watchdog triggers reset after 500ms
}
```

### System Tests

#### 24-Hour Stability Test
```python
import requests
import time
import datetime

URL = "http://192.168.1.100:8080"

start_time = datetime.datetime.now()
errors = 0

while (datetime.datetime.now() - start_time).total_seconds() < 86400:  # 24 hours
    try:
        status = requests.get(f"{URL}/status", timeout=5).json()

        # Log telemetry
        print(f"[{datetime.datetime.now()}] Lux: {status['lux']:.1f}, "
              f"Duty: {status['duty']:.2f}, Fault: {status['fault']}")

        # Check for anomalies
        if status['lux'] < 0 or status['lux'] > 200000:
            print(f"ERROR: Lux out of range: {status['lux']}")
            errors += 1

        if status['duty'] < 0 or status['duty'] > 1:
            print(f"ERROR: Duty out of range: {status['duty']}")
            errors += 1

    except Exception as e:
        print(f"ERROR: Request failed: {e}")
        errors += 1

    time.sleep(60)  # Poll every minute

print(f"Stability test complete. Errors: {errors}")
```

#### Power Cycle Test
```bash
# Repeat 100 times:
for i in {1..100}; do
  echo "Cycle $i"

  # Power off (via smart plug or relay)
  power_off_controller
  sleep 5

  # Power on
  power_on_controller
  sleep 30  # Wait for boot

  # Verify operational
  curl -s http://192.168.1.100:8080/status | jq '.status'

  # Expected: "OK"
done
```

#### Network Failure Recovery
1. Start controller with WiFi connected
2. Verify HTTP API accessible
3. Disconnect WiFi router
4. Wait 60 seconds
5. Reconnect WiFi router
6. Wait 60 seconds
7. Verify HTTP API accessible again
8. Verify control loop continues (if auto mode)

---

## Test Tools

### Hardware
- **Oscilloscope:** PWM frequency/duty measurement
- **Logic Analyzer:** RS-485 DE/RE timing, Modbus frames
- **Lux Meter:** Calibrated reference for sensor validation
- **Multimeter:** Voltage/continuity checks
- **Power Supply:** Adjustable 12-24V for sensor
- **Smart Plug:** Automated power cycling

### Software
- **curl:** HTTP API testing
- **nc (netcat):** UDP discovery testing
- **jq:** JSON parsing in bash scripts
- **Postman:** Interactive API testing
- **Python requests:** Automated testing scripts
- **Wireshark:** Network traffic analysis
- **idf.py monitor:** Serial console logging

---

## Test Checklist

### Pre-Release
- [ ] All Phase 1-7 unit tests pass
- [ ] All integration tests pass
- [ ] HTTP API endpoints validated
- [ ] UDP discovery functional
- [ ] Config persistence verified
- [ ] Closed-loop control stable
- [ ] 24-hour stability test passed
- [ ] Power cycle test passed (100 cycles)
- [ ] Network failure recovery verified
- [ ] No memory leaks (ESP-IDF heap tracing)
- [ ] Watchdog protection active
- [ ] All error conditions handled gracefully

### Regression Testing
After any code change, run:
1. Phase-specific unit tests
2. Full integration test suite
3. 1-hour stability test
4. Power cycle test (10 cycles)

---

## Defect Tracking

### Bug Report Template
```markdown
## Bug Description
[Clear description of the issue]

## Steps to Reproduce
1. [Step 1]
2. [Step 2]
3. [Observed behavior]

## Expected Behavior
[What should happen]

## Actual Behavior
[What actually happened]

## Environment
- ESP32 variant: [S3/Classic/C3]
- Firmware version: [git hash]
- Hardware: [Sensor model, LED driver, etc.]

## Logs
```
[Relevant logs]
```

## Severity
[Critical / High / Medium / Low]
```

---

## Performance Benchmarks

### Target Metrics
- **HTTP API latency:** <50ms per request
- **Control loop jitter:** ±10ms (target 200ms interval)
- **Sensor read time:** <500ms (including retries)
- **PWM update latency:** <10ms
- **Boot time:** <10 seconds to operational
- **Memory usage:** <100 KB heap, <50 KB stack
- **Uptime:** >720 hours (30 days) without reboot

### Measurement
```c
// API latency
uint64_t start = esp_timer_get_time();
handle_status_get(req);
uint64_t elapsed = esp_timer_get_time() - start;
ESP_LOGI(TAG, "API latency: %llu us", elapsed);

// Control loop jitter
static uint64_t last_time = 0;
uint64_t now = esp_timer_get_time();
if (last_time > 0) {
    uint64_t interval = now - last_time;
    ESP_LOGI(TAG, "Loop interval: %llu us (target: 200000)", interval);
}
last_time = now;
```

---

## Conclusion

This comprehensive testing plan ensures the Controller PoC is:
- **Functional:** All features work as specified
- **Reliable:** Handles errors gracefully, recovers from faults
- **Stable:** Runs continuously without crashes or memory leaks
- **Performant:** Meets latency and update rate requirements

Run tests incrementally during development and regression test after each change.
