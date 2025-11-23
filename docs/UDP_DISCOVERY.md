# UDP Discovery Protocol

## Overview

UDP discovery allows the Calibrator application to automatically find controllers on the local network without manual IP configuration.

## Protocol Details

### Discovery Request (Calibrator → Controller)

**Transport:** UDP broadcast

**Destination:** `255.255.255.255:8888` (configurable port)

**Payload (JSON):**
```json
{
  "discover": "controller"
}
```

**Alternative formats (also supported):**
- Plain text: `"DISCOVER_CONTROLLER"`
- Empty packet (any UDP packet to discovery port triggers response)

---

### Discovery Response (Controller → Calibrator)

**Transport:** UDP unicast

**Source:** Controller's IP address, ephemeral port

**Destination:** Calibrator's IP:port (from received packet)

**Payload (JSON):**
```json
{
  "role": "controller",
  "name": "Controller-A1B2C3",
  "ip": "192.168.1.100",
  "port": 8080,
  "udp_port": 8888
}
```

**Fields:**
- `role` (string): Always "controller" (for future device type filtering)
- `name` (string): Device name from config (`ctrl/name`)
- `ip` (string): Controller's current IP address (IPv4)
- `port` (int): HTTP API port for control/telemetry
- `udp_port` (int): UDP discovery port (for reference)

---

## Implementation

### UDP Listener Task

**Purpose:** Listen for discovery broadcasts and respond.

**Pseudocode:**
```c
static void udp_discovery_task(void *arg) {
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    // Bind to discovery port
    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(s_udp_port),
        .sin_addr.s_addr = htonl(INADDR_ANY)
    };
    bind(sock, (struct sockaddr*)&addr, sizeof(addr));

    // Enable SO_REUSEADDR for multiple listeners (optional)
    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    uint8_t rx_buf[256];
    struct sockaddr_in src_addr;
    socklen_t src_len = sizeof(src_addr);

    while (1) {
        int len = recvfrom(sock, rx_buf, sizeof(rx_buf) - 1, 0,
                          (struct sockaddr*)&src_addr, &src_len);

        if (len > 0) {
            rx_buf[len] = '\0';

            // Parse and validate request (JSON or plain text)
            if (is_valid_discovery_request(rx_buf, len)) {
                // Build response
                char response[256];
                build_discovery_response(response, sizeof(response));

                // Send response to requester
                sendto(sock, response, strlen(response), 0,
                      (struct sockaddr*)&src_addr, src_len);

                ESP_LOGI(TAG, "Discovery response sent to %s:%d",
                        inet_ntoa(src_addr.sin_addr), ntohs(src_addr.sin_port));
            }
        }
    }
}
```

### Request Validation

```c
static bool is_valid_discovery_request(const uint8_t *data, int len) {
    // Accept JSON format
    cJSON *root = cJSON_Parse((char*)data);
    if (root) {
        cJSON *discover = cJSON_GetObjectItem(root, "discover");
        if (discover && cJSON_IsString(discover)) {
            bool valid = (strcmp(discover->valuestring, "controller") == 0);
            cJSON_Delete(root);
            return valid;
        }
        cJSON_Delete(root);
    }

    // Accept plain text format
    if (strstr((char*)data, "DISCOVER_CONTROLLER") != NULL) {
        return true;
    }

    // Accept any packet (optional, less secure)
    return true;  // Or false for strict validation
}
```

### Response Builder

```c
static void build_discovery_response(char *buf, size_t buf_len) {
    // Get device name from config
    char name[32] = "Controller-000000";
    config_store_get_str("cfg", "ctrl/name", name, sizeof(name));

    // Get current IP address
    char ip[16] = "0.0.0.0";
    net_mgr_get_ip(ip, sizeof(ip));

    // Get HTTP port from config
    uint32_t http_port = 8080;
    config_store_get_u32("cfg", "ctrl/api_port", &http_port);

    // Get UDP port from config
    uint32_t udp_port = 8888;
    config_store_get_u32("cfg", "ctrl/udp_port", &udp_port);

    // Build JSON response
    snprintf(buf, buf_len,
        "{"
        "\"role\":\"controller\","
        "\"name\":\"%s\","
        "\"ip\":\"%s\","
        "\"port\":%lu,"
        "\"udp_port\":%lu"
        "}",
        name, ip, http_port, udp_port
    );
}
```

---

## Configuration

### Config Store Keys (Namespace: "cfg")
- `ctrl/udp_port`: UDP discovery port (default: 8888)
- `ctrl/name`: Device name included in response
- `ctrl/api_port`: HTTP API port included in response

---

## Integration with Framework

### Option 1: Custom UDP Listener (Recommended for PoC)

Implement simple UDP listener in `controller_server` component:

```c
// In controller_server_start():
xTaskCreate(udp_discovery_task, "udp_discovery", 4096, NULL, 5, NULL);
```

**Pros:**
- Simple, self-contained
- No dependencies on framework UDP broadcast component
- Full control over protocol

**Cons:**
- Separate implementation from framework's `udp_broadcast`

---

### Option 2: Extend Framework UDP Broadcast Component

Modify `framework/components/udp_broadcast` to support receive mode:

**Current framework component:**
- Only supports *sending* periodic broadcasts
- Used for beacon/announcement scenarios

**Enhancement needed:**
- Add `udp_broadcast_listen()` API
- Support custom response handler callback

**Example API:**
```c
typedef void (*udp_discovery_handler_t)(const char* request, struct sockaddr_in* src);

esp_err_t udp_broadcast_set_discovery_handler(udp_discovery_handler_t handler);
```

**Decision:** Use Option 1 for PoC simplicity. Framework enhancement is future work.

---

## Security Considerations

### Broadcast Traffic
- **Attack vector:** Malicious discovery requests could flood controller
- **Mitigation:**
  - Rate limiting (max N responses per second)
  - Response only when WiFi is connected
  - Optional: Require auth token in discovery request

### Information Disclosure
- **Risk:** Exposes device name, IP, ports to local network
- **Mitigation:**
  - Discovery only works on local subnet (broadcast limitation)
  - No sensitive data in response
  - Optional: Disable discovery after first use

### Implementation (Rate Limiting)

```c
static uint32_t last_response_time = 0;
static const uint32_t MIN_RESPONSE_INTERVAL_MS = 1000; // 1 second

// In udp_discovery_task:
uint32_t now = esp_timer_get_time() / 1000;
if (now - last_response_time < MIN_RESPONSE_INTERVAL_MS) {
    ESP_LOGW(TAG, "Discovery rate limit: ignoring request");
    continue;
}
last_response_time = now;
```

---

## Testing

### Manual Test (Linux/macOS)

**Send discovery request:**
```bash
echo '{"discover":"controller"}' | nc -u -b 255.255.255.255 8888
```

**Expected response:**
```json
{"role":"controller","name":"Controller-A1B2C3","ip":"192.168.1.100","port":8080,"udp_port":8888}
```

### Python Test Script

```python
import socket
import json

# Send discovery request
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
sock.settimeout(5.0)

request = json.dumps({"discover": "controller"})
sock.sendto(request.encode(), ("255.255.255.255", 8888))

# Receive response
try:
    data, addr = sock.recvfrom(1024)
    response = json.loads(data.decode())
    print(f"Found controller: {response['name']} at {response['ip']}:{response['port']}")
except socket.timeout:
    print("No controller found")
```

### Integration Test

1. Start controller on network
2. Run Calibrator discovery
3. Verify Calibrator auto-populates controller IP and port
4. Test with multiple controllers on same network

---

## Workflow: Calibrator Perspective

```
┌──────────────┐
│  Calibrator  │
└──────┬───────┘
       │
       │ 1. Broadcast {"discover":"controller"} to 255.255.255.255:8888
       ▼
┌──────────────────────────────────┐
│   Network (local subnet)         │
└────┬─────────────────────────┬───┘
     │                         │
     ▼                         ▼
┌────────────────┐    ┌────────────────┐
│ Controller-001 │    │ Controller-002 │
└────────┬───────┘    └────────┬───────┘
         │                     │
         │ 2. Respond with details
         ▼                     ▼
    ┌────────────────────────────┐
    │ Calibrator receives:       │
    │ - Controller-001: 192...100│
    │ - Controller-002: 192...101│
    └────────────────────────────┘
```

**User Experience:**
1. User opens Calibrator app
2. Clicks "Discover Controllers"
3. Calibrator shows list of found controllers
4. User selects controller from list
5. Calibrator connects to HTTP API automatically

---

## Error Handling

### No WiFi Connection
```c
if (!net_mgr_is_ready()) {
    ESP_LOGW(TAG, "Discovery ignored: WiFi not connected");
    continue;
}
```

### Failed to Get IP
```c
char ip[16];
if (net_mgr_get_ip(ip, sizeof(ip)) != ESP_OK) {
    ESP_LOGE(TAG, "Failed to get IP for discovery response");
    continue;
}
```

### Socket Errors
```c
if (sock < 0) {
    ESP_LOGE(TAG, "Failed to create UDP socket: %d", errno);
    vTaskDelay(pdMS_TO_TICKS(5000)); // Retry after 5s
    continue;
}
```

---

## Future Enhancements

### mDNS/Bonjour Support
Instead of custom UDP protocol, use standard mDNS:

```c
mdns_init();
mdns_hostname_set("controller-abc123");
mdns_instance_name_set("Light Controller");
mdns_service_add(NULL, "_http", "_tcp", 8080, NULL, 0);
```

**Benefits:**
- Industry standard (Bonjour/Zeroconf)
- Better device enumeration
- Built-in service discovery

**Tradeoffs:**
- Requires mDNS library (included in ESP-IDF)
- Calibrator needs mDNS client support

### Encrypted Discovery
Add challenge-response to prevent spoofing:

**Request:**
```json
{
  "discover": "controller",
  "challenge": "random_nonce"
}
```

**Response:**
```json
{
  "role": "controller",
  "name": "Controller-A1B2C3",
  "ip": "192.168.1.100",
  "port": 8080,
  "signature": "HMAC(challenge, shared_key)"
}
```

### Multiple Network Interfaces
Support both WiFi and Ethernet discovery:

```c
// Bind to specific interface
struct sockaddr_in addr = {
    .sin_family = AF_INET,
    .sin_port = htons(8888),
    .sin_addr.s_addr = inet_addr("192.168.1.100") // Specific interface
};
```

---

## Implementation Checklist

- [ ] Create UDP socket listener task
- [ ] Parse JSON discovery requests
- [ ] Build JSON response with device info
- [ ] Send unicast response to requester
- [ ] Load UDP port from config_store
- [ ] Check WiFi status before responding
- [ ] Add rate limiting (1 response/second)
- [ ] Test with broadcast from Calibrator
- [ ] Verify multiple controllers respond
- [ ] Handle socket errors gracefully
