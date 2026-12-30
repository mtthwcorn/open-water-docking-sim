# Dock sensors

Live dashboard for the connected Arduino UNO R4 WiFi, SparkFun TCA9548A Qwiic mux, and two Pimoroni PIM745 Multi-Sensor Sticks. No camera, OpenCV, cloud service, or extra Python packages.

## Open

Double-click **Start.command**, then use **http://127.0.0.1:8766/**. Keep its Terminal window open while using the dashboard. If the bridge is already running, the launcher simply opens it.

Upload the included DockSensors sketch to the board before starting the bridge. The reference setup used a mux at **0x70** on the UNO R4's **Qwiic / Wire1** socket, with motion sensors at **0x6A** on mux ports **0 and 1**. Both sticks must be on separate numbered mux ports.

## Use

1. Move one stick at a time and use its Name menu to label it Left handle or Right handle.
2. Hold the sticks steady in their intended neutral positions. Select **Set both to neutral**.
3. Watch the angle from neutral, pitch, roll, rotation speed, and three acceleration traces.
4. **Download last 60 s** exports the real readings collected while this tab is open. If it has been open less than a minute, it exports the shorter available recording.

Pitch and roll are gravity-referenced estimates. The angle from neutral is the unsigned angle between the starting and current gravity directions (0–180°); it does not distinguish forward from reverse or rotation about vertical. It is a diagnostic dashboard, not a calibrated gear/throttle controller. Neutral resets on page reload. Sensor names persist by mux channel and I²C address in this browser.

Acceleration is in sensor-body coordinates, in m/s², including gravity (~9.81 m/s² total at rest). Gyroscope readings are in degrees/second. The pose view intentionally fixes heading: these sticks have no magnetometer and cannot give drift-free yaw, displacement, or absolute XYZ location. Fast linear acceleration can affect the tilt estimate.

The UI blanks stale readings, disables neutral capture, and shows connection recovery instructions if USB or a sensor is lost. USB is retried every second; the mux is rescanned every five seconds. Data and the 60-second CSV buffer stay local.

## Files / running manually

- `server.py`: Python 3 standard-library USB reader, gravity filter, and local-only HTTP/event stream.
- `web/`: dashboard with live data only; no simulated/demo input.
- `firmware/DockSensors/DockSensors.ino`: direct-register motion reader; only Arduino Wire is needed.
- `test_bridge.py`: stationary/rotating orientation, distinct sensor identity, malformed-data and stale-state checks.

Run `python3 server.py` with a single Arduino connected. The default Mac device pattern is `/dev/cu.usbmodem*`. If more than one device matches, select the board with `python3 server.py --port /dev/cu.usbmodemYOURPORT` or set `DOCK_PORT` to the exact path before launching. Use the Arduino IDE port menu to identify your board.

Firmware: compile/upload for `arduino:renesas_uno:unor4wifi`. Accelerometer: ±4 g at 104 Hz; gyro: ±500°/s at 104 Hz; output target 50 Hz (measured about 45 Hz with both sensors). Data is JSON lines at 115200 baud. The bridge is available at `/api/state` and `/events` for later simulator integration.

## Hardware references

- [Pimoroni PIM745 Multi-Sensor Stick](https://shop.pimoroni.com/products/multi-sensor-stick)
- [ST LSM6DS3TR-C datasheet](https://www.st.com/resource/en/datasheet/lsm6ds3tr-c.pdf)
- [Arduino UNO R4 WiFi Qwiic documentation](https://docs.arduino.cc/tutorials/uno-r4-wifi/qwiic/)

The dashboard reads the stick's LSM6DS3TR-C motion sensor. Its environmental and light sensors are not part of this motion check.
