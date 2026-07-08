# MQTT Smoke Test

This is an independent Qt command-line MQTT test. It does not use the existing
QML, RTSP, camera, inference, SOP, TL3576, Docker, or RK3576 SDK code.

## Topology

```text
Windows host <-> Ubuntu VM
```

Recommended first-stage setup:

- Ubuntu VM runs Mosquitto Broker.
- Ubuntu VM runs `mqtt_smoke_test --role ubuntu`.
- Windows host runs `mqtt_smoke_test --role windows`.

Qt versions do not need to match. Windows may use Qt 6.10.2 and Ubuntu may use
Qt 5.x, as long as both sides have the Qt MQTT module.

## Topics

```text
vision/test/to-ubuntu
vision/test/to-windows
vision/test/status
vision/v1/detect/request
vision/v1/detect/accepted
vision/v1/detect/result
```

Role behavior:

- Windows subscribes `vision/test/to-windows`, `vision/test/status`,
  `vision/v1/detect/accepted`, and `vision/v1/detect/result`.
- Windows publishes heartbeat to `vision/test/status` and
  `vision/test/to-ubuntu`.
- Ubuntu subscribes `vision/test/to-ubuntu`, `vision/test/status`, and
  `vision/v1/detect/request`.
- Ubuntu publishes heartbeat to `vision/test/status` and
  `vision/test/to-windows`.
- Windows sends one simulated `detect/request` after connection.
- Ubuntu replies with `detect/accepted`, then sends `detect/result` after about
  500 ms.

All important test messages use QoS 1 and `retain=false`. Heartbeat on
`vision/test/status` uses QoS 0.

## Ubuntu Mosquitto Broker

Install:

```bash
sudo apt update
sudo apt install -y mosquitto mosquitto-clients
```

Create test config:

```bash
sudo tee /etc/mosquitto/conf.d/vision-test.conf >/dev/null <<'EOF'
listener 1883 0.0.0.0
allow_anonymous true
EOF
```

Start and check:

```bash
sudo systemctl restart mosquitto
sudo systemctl enable mosquitto
sudo ss -lntp | grep 1883
```

Anonymous access is only for current LAN smoke testing. Production deployment
must use username/password, ACL, and TLS when needed.

## Network Checks

Ubuntu:

```bash
ip -4 addr
sudo ss -lntp | grep 1883
sudo ufw status
```

Windows PowerShell:

```powershell
ping <UBUNTU_VM_IP>
Test-NetConnection <UBUNTU_VM_IP> -Port 1883
```

Prefer bridged VM networking. If using NAT, configure port forwarding from the
Windows host to the Ubuntu VM TCP port 1883.

## CLI Verification Before Qt

Ubuntu subscribes:

```bash
mosquitto_sub -h 127.0.0.1 -p 1883 -t 'vision/test/#' -v
```

Windows publishes, CMD style:

```bat
mosquitto_pub -h <UBUNTU_VM_IP> -p 1883 ^
  -t "vision/test/from-windows" ^
  -m "hello from windows"
```

Windows PowerShell single line:

```powershell
mosquitto_pub -h <UBUNTU_VM_IP> -p 1883 -t "vision/test/from-windows" -m "hello from windows"
```

Reverse direction:

```bash
mosquitto_pub -h 127.0.0.1 -p 1883 -t "vision/test/from-ubuntu" -m "hello from ubuntu"
```

On Windows:

```powershell
mosquitto_sub -h <UBUNTU_VM_IP> -p 1883 -t "vision/test/#" -v
```

Only start Qt MQTT debugging after Mosquitto CLI can send and receive both ways.

## Qt MQTT Environment Checks

Windows Qt 6:

```powershell
Get-ChildItem D:\mySoftware\Qt -Recurse -Filter Qt6MqttConfig.cmake
Get-ChildItem D:\mySoftware\Qt -Recurse -Include Qt6Mqtt.dll,Qt6Mqtt.lib -File
```

Windows Qt 5:

```powershell
Get-ChildItem D:\mySoftware\Qt -Recurse -Filter Qt5MqttConfig.cmake
Get-ChildItem D:\mySoftware\Qt -Recurse -Include Qt5Mqtt.dll,Qt5Mqtt.lib -File
```

Ubuntu:

```bash
find /usr /opt "$HOME" -name Qt5MqttConfig.cmake -o -name 'libQt5Mqtt.so*' 2>/dev/null
find /usr /opt "$HOME" -path '*QtMqtt/QMqttClient' 2>/dev/null
```

If Qt MQTT is missing, install the matching Qt MQTT development package or add
the Qt MQTT module through the Qt installer/maintenance tool. Do not switch to
Paho or Mosquitto C client until Qt MQTT is confirmed unavailable.

## Build

CMake supports both Qt 5 and Qt 6:

```cmake
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Mqtt)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Mqtt)
```

### Windows

Use a Developer Command Prompt or a terminal where the selected Qt CMake package
is visible.

Example for Qt 6.10.2 MSVC:

```powershell
cd E:\study\TL3576NanoQmlMonitor1\mqtt_smoke_test
cmake -S . -B build-windows -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH="D:\mySoftware\Qt\6.10.2\msvc2022_64"
cmake --build build-windows --config Release
```

Run:

```powershell
.\build-windows\Release\mqtt_smoke_test.exe --role windows --host <UBUNTU_VM_IP> --port 1883
```

### Ubuntu

```bash
cd /path/to/TL3576NanoQmlMonitor1/mqtt_smoke_test
cmake -S . -B build-ubuntu
cmake --build build-ubuntu -j"$(nproc)"
```

Run:

```bash
./build-ubuntu/mqtt_smoke_test --role ubuntu --host 127.0.0.1 --port 1883
```

## Qt Program Verification

1. Start Mosquitto on Ubuntu.
2. Start Ubuntu role:

   ```bash
   ./build-ubuntu/mqtt_smoke_test --role ubuntu --host 127.0.0.1 --port 1883
   ```

3. Start Windows role:

   ```powershell
   .\build-windows\Release\mqtt_smoke_test.exe --role windows --host <UBUNTU_VM_IP> --port 1883
   ```

4. Confirm both terminals continuously receive heartbeat JSON.
5. Confirm Windows publishes `detect/request`.
6. Confirm Ubuntu publishes `detect/accepted` and `detect/result`.
7. Confirm Windows logs task matching and elapsed times.
8. Stop Mosquitto and confirm clients log disconnect/reconnect attempts.
9. Restart Mosquitto and confirm both clients reconnect automatically.

## Expected Logs

Windows:

```text
[2026-07-07T10:00:00.000Z] [windows] Connected
[2026-07-07T10:00:01.000Z] [windows] TX packetId=... topic=vision/test/status qos=0 retain=false payload={"seq":"1","source":"windows","type":"heartbeat","utcMs":"..."}
[2026-07-07T10:00:01.500Z] [windows] TX packetId=... topic=vision/v1/detect/request qos=1 retain=false payload={...}
[2026-07-07T10:00:01.510Z] [windows] detect/accepted matched taskId=windows-cam01-000001-... request->accepted=... ms
[2026-07-07T10:00:02.010Z] [windows] detect/result matched taskId=windows-cam01-000001-... status=ok request->accepted=... ms request->result=... ms
```

Ubuntu:

```text
[2026-07-07T10:00:00.000Z] [ubuntu] Connected
[2026-07-07T10:00:01.500Z] [ubuntu] RX topic=vision/v1/detect/request localUtcMs=... payload={...}
[2026-07-07T10:00:01.510Z] [ubuntu] TX packetId=... topic=vision/v1/detect/accepted qos=1 retain=false payload={...}
[2026-07-07T10:00:02.010Z] [ubuntu] TX packetId=... topic=vision/v1/detect/result qos=1 retain=false payload={...}
```

## Troubleshooting

| Symptom | Check | Fix |
| --- | --- | --- |
| Windows cannot connect to Ubuntu 1883 | `Test-NetConnection <UBUNTU_VM_IP> -Port 1883` | Use bridged networking or configure NAT port forwarding. |
| VM IP is unreachable | `ping <UBUNTU_VM_IP>` | Check VM network mode, subnet, and firewall. |
| Mosquitto only listens on localhost | `sudo ss -lntp | grep 1883` | Add `listener 1883 0.0.0.0` and restart Mosquitto. |
| Ubuntu firewall blocks broker | `sudo ufw status` | `sudo ufw allow 1883/tcp`. |
| Windows firewall blocks test | Windows Defender Firewall rules | Allow outbound/inbound test traffic if needed. |
| CMake cannot find Qt MQTT | `Qt5MqttConfig.cmake` or `Qt6MqttConfig.cmake` missing | Install matching Qt MQTT module/dev package. |
| App starts then peer drops | Duplicate `clientId` | This app generates unique IDs; avoid manually forcing duplicates later. |
| Reconnect never succeeds after broker restore | Broker not listening or firewall still blocks | Re-check `ss`, `systemctl status mosquitto`, and port test. |

## Acceptance

- Windows and Ubuntu continuously receive heartbeat messages.
- Windows sends `detect/request`.
- Ubuntu replies with `detect/accepted` and `detect/result`.
- Windows matches responses by `taskId` and prints elapsed times.
- Clients log reconnect attempts after Broker stops.
- Clients automatically recover after Broker restarts.
