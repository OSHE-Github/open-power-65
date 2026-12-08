# PowerMeter Desktop Dashboard

An expandable, read-only, live PC dashboard for the ESP32 WebSocket power meter.

## Run (Windows PowerShell)

From this folder:

```powershell
py -m pip install -r requirements.txt
py dashboard.py
```

If `py` is unavailable, use `python` instead. Keep the ESP32 firmware configured to connect to `ws://<YOUR_PC_IP>:8080` and allow inbound TCP 8080 in Windows Firewall.

**Do not run the old `server.py` at the same time.** This dashboard starts its own WebSocket server on port 8080.

## Current packet protocol (unchanged)

540 bytes per binary WebSocket message, `struct.unpack('<135f', message)`:

- Floats 0–129: one voltage waveform, nominally 7,800 samples/s
- Float 130: internal temperature (assumed °C)
- Float 131: DC voltage (assumed V)
- Float 132: DC current (assumed A)
- Float 133: AC voltage RMS (assumed V)
- Float 134: AC current RMS (assumed A)

The sample axis is local to each packet; the packet timestamp comes from the PC. The frequency spectrum uses `numpy.fft.rfft` on 130 samples, giving 60 Hz bin spacing. A 130-point FFT is supported by NumPy (no power-of-two restriction).

## Tabs

- **Live waveform:** latest 130 samples, with sample markers and freeze control
- **History:** selectable measurement channel and elapsed time range
- **FFT spectrum:** positive-frequency magnitude of latest waveform
- **Device controls:** *disabled* placeholders for future firmware commands; local max-threshold alerts are working
- **Event log:** connections, errors and alert events
- **CSV recording:** one row per received packet containing all 135 floats

## Architecture

- `protocol.py`: packet definition and decoder; change this when firmware protocol changes
- `server.py`: asyncio WebSocket server running on a dedicated background thread
- `dashboard.py`: PySide6 UI, pyqtgraph plots, recording and local alerts

UI widgets are modified only from the main Qt thread. The network thread passes decoded packets through a bounded `queue.Queue`, and the UI timer refreshes ~30 times/second. While drawing shows the latest packet, history and recording process all queued packets until backlog limits are reached. Recording long sessions writes substantial CSV data; monitor disk space. The graph's waveform units are labeled **raw units** until the physical ADC scale and calibration are defined.

## Future bidirectional command protocol

Do not send commands yet: the ESP32 code only implements telemetry. Later we can define JSON text WebSocket messages, e.g. `{"type":"set_stream","enabled":true}` with acknowledgment and device IDs. Design command handling and authorization before enabling these controls.

## Notes

- The app expects only one actively streaming ESP32 for now. Multiple connections count toward the status, but their data is mixed without a device ID in the wire format.
- Sample values are assumed little-endian IEEE754 float32.
- A 130-sample waveform at 7.8 kSa/s covers exactly 1/60 s in sample intervals; this does not guarantee the real signal is exactly 60 Hz.
- Local alerts only log threshold crossings at most once every 10 seconds per metric; they do not affect the ESP32.
- This is an instrumentation prototype, not a safety-rated electrical protection device.
