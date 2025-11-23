# Controller PoC Architecture

## Overview
Closed-loop light controller with DFrobot RS-485 lux sensor, PWM LED control, HTTP API, and UDP discovery.

**Target Hardware:** ESP32-S3

## System Components

```
┌─────────────────────────────────────────────────────────────┐
│                         Controller                          │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  ┌──────────────┐         ┌──────────────┐                │
│  │ UDP Discovery│◄────────┤   net_mgr    │                │
│  │   Responder  │         │   (WiFi)     │                │
│  └──────────────┘         └──────────────┘                │
│         │                                                   │
│         ▼                                                   │
│  ┌──────────────────────────────────────────┐             │
│  │      controller_server (HTTP)            │             │
│  │  GET /status  POST /pwm  POST /target    │             │
│  └──────────────┬───────────────────────────┘             │
│                 │                                           │
│                 ▼                                           │
│  ┌──────────────────────────────────────────┐             │
│  │         Control Logic Layer              │             │
│  │  (Manual PWM mode / Auto target-lux)     │             │
│  └───────┬──────────────────────┬───────────┘             │
│          │                      │                           │
│          ▼                      ▼                           │
│  ┌──────────────┐       ┌──────────────┐                  │
│  │ pwm_service  │       │ lux_sensor   │                  │
│  │   (LEDC)     │       │  _dfrobot    │                  │
│  └──────┬───────┘       └──────┬───────┘                  │
│         │                      │                           │
│         ▼                      ▼                           │
│  ┌──────────────┐       ┌──────────────┐                  │
│  │   GPIO 10    │       │  rs485_drv   │                  │
│  │   (PWM out)  │       │ (UART1+DE/RE)│                  │
│  └──────────────┘       └──────┬───────┘                  │
│                                │                           │
│                                ▼                           │
│                         ┌──────────────┐                  │
│                         │ DFrobot Lux  │                  │
│                         │Sensor (0x01) │                  │
│                         └──────────────┘                  │
│                                                             │
│  ┌──────────────────────────────────────────┐             │
│  │        config_store (NVS)                │             │
│  │  Namespace: "cfg"                        │             │
│  │  - ctrl/*, rs485/*, pwm/*, sensor/*      │             │
│  └──────────────────────────────────────────┘             │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

## Startup Sequence

1. **Phase 1: Core Infrastructure** (via `app_startup_run_generic()`)
   - Initialize NVS flash
   - Start event_bus, config_mgr, wdt_mgr

2. **Phase 2: Network Layer**
   - Start net_mgr (WiFi connection)
   - Start provisioning if needed

3. **Phase 3: Network Services**
   - Start SNTP, HTTP UI (optional), OTA, UDP broadcast

4. **Phase 4: Application Services** (controller-specific)
   - Load configuration from config_store
   - Initialize RS-485 driver (UART1, GPIO 17/18/19)
   - Initialize DFrobot lux sensor wrapper
   - Initialize PWM service (LEDC, GPIO 10)
   - Start HTTP API server (port 8080)
   - Start UDP discovery responder (port 8888)
   - Start control loop task (200ms update rate)

## Data Flow

### Manual PWM Mode
1. Calibrator sends `POST /pwm {"duty": 0.5}`
2. `controller_server` validates and calls `pwm_service_set_duty(0.5)`
3. `pwm_service` clamps to min/max limits and applies to LEDC
4. Calibrator polls `GET /status` to read lux from sensor

### Auto Target-Lux Mode
1. Calibrator sends `POST /target {"lux": 15000}`
2. `controller_server` stores target and switches to auto mode
3. Control loop task (200ms):
   - Read current lux via `lux_sensor_dfrobot_read()`
   - Calculate error: `error = target_lux - current_lux`
   - Apply simple proportional control: `duty += Kp * error`
   - Clamp duty and call `pwm_service_set_duty(duty)`
   - Apply smoothing/ramping
4. Calibrator polls `GET /status` to monitor progress

### UDP Discovery
1. Calibrator broadcasts `{"discover": "controller"}` to `255.255.255.255:8888`
2. Controller's UDP listener receives packet
3. Controller responds with JSON: `{"role": "controller", "name": "Controller-ABC123", "ip": "192.168.1.100", "port": 8080, "udp_port": 8888}`

## Configuration

All settings stored in NVS via `config_store` with namespace `"cfg"`. Components load config at startup with hardcoded defaults as fallback.

### Hardcoded Defaults (ESP32-S3)

**RS-485:**
- TX GPIO: 17 (UART1 TX)
- RX GPIO: 18 (UART1 RX)
- DE/RE GPIO: 19 (Driver Enable/Receiver Enable control)
- UART port: 1 (UART_NUM_1)
- Baud rate: 9600
- Sensor address: 0x01

**PWM:**
- GPIO: 10
- Frequency: 5000 Hz
- Resolution: 10 bits (1024 steps)
- Min duty: 0%
- Max duty: 100%

**Network:**
- HTTP API port: 8080
- UDP discovery port: 8888
- Device name: "Controller-<MAC>" (e.g., "Controller-A1B2C3")

**Sensor:**
- Read interval: 200 ms

**Control Loop:**
- Mode: Manual (0)
- Kp gain: 1.0 (stored as 1000)
- Update rate: 200 ms
- Target lux: 0 (not set)
- Deadband: 50 lux

### Config Store Keys

**Identity:**
- `ctrl/name` (string): Device name (default: "Controller-<MAC>")
- `ctrl/api_port` (u32): HTTP API port (default: 8080)
- `ctrl/udp_port` (u32): UDP discovery port (default: 8888)

**RS-485:**
- `rs485/uart` (u32): UART port number (default: 1)
- `rs485/tx` (u32): TX GPIO (default: 17)
- `rs485/rx` (u32): RX GPIO (default: 18)
- `rs485/de` (u32): DE/RE GPIO (default: 19)
- `rs485/baud` (u32): Baud rate (default: 9600)
- `rs485/address` (u32): Sensor Modbus address (default: 0x01)

**PWM:**
- `pwm/gpio` (u32): PWM output GPIO (default: 10)
- `pwm/freq` (u32): PWM frequency Hz (default: 5000)
- `pwm/res_bits` (u32): Resolution bits (default: 10)
- `pwm/min_duty` (u32): Min duty % (default: 0)
- `pwm/max_duty` (u32): Max duty % (default: 100)

**Sensor:**
- `sensor/read_interval_ms` (u32): Poll interval (default: 200)

**Control Loop:**
- `loop/enabled` (u32): 0=manual, 1=auto (default: 0)
- `loop/kp` (u32): Proportional gain (scaled by 1000) (default: 1000 = 1.0)
- `loop/update_ms` (u32): Control update rate (default: 200)
- `loop/target_lux` (u32): Target lux setpoint (default: 0, persisted on change)
- `loop/deadband_lux` (u32): Deadband in lux (default: 50)

**Calibration (optional for local mapping):**
- `cal/a`, `cal/b`, `cal/rms`, `cal/max`, `cal/points`, `cal/ts`, `cal/controller_name`

### Configuration Behavior

- **On first boot:** All defaults written to NVS
- **On subsequent boots:** Load from NVS, fall back to defaults if missing/invalid
- **Invalid config:** Use default, log warning, continue boot (don't abort)
- **Persistence:**
  - Mode (`loop/enabled`) and target lux persist across reboots
  - Current PWM duty in manual mode does NOT persist (resets to 0)

## Error Handling

### Sensor Communication Failures
- Retry on CRC/timeout (up to 3 consecutive failures)
- If threshold exceeded:
  - Mark sensor as faulted
  - Hold last valid lux reading
  - Set status to "SENSOR_FAULT"
  - Report fault in telemetry
  - If in auto mode, disable auto and hold current PWM

### Network Failures
- WiFi disconnect: net_mgr handles reconnection
- HTTP request errors: Return proper HTTP status codes and JSON errors

### Watchdog
- Register critical tasks with wdt_mgr
- Ensure sensor read and control loop tasks don't block

## Threading Model

- **Main task**: Startup, initialization
- **HTTP server task**: esp_http_server handles requests (ESP-IDF manages threading)
- **UDP listener task**: Dedicated task for discovery protocol
- **Control loop task**: FreeRTOS task running at 200ms interval (auto mode only)
- **Sensor read task**: Can be part of control loop or separate periodic task

## Memory Considerations

- Small RAM footprint (no large buffers)
- Config stored in NVS (persistent)
- Minimal telemetry history (not required for PoC)

## Security

- No authentication for PoC (open HTTP API)
- Future: Add token-based auth for HTTP endpoints

## Performance

- Control loop: 200ms update rate (5 Hz)
- Sensor read: 200ms interval
- HTTP API: On-demand (Calibrator polls as needed)
- PWM: 5000 Hz, 10-bit resolution (1024 steps)
