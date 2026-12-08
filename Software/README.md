# PowerMeter — Open Power 65

**Development status: Alpha / active development — simulated telemetry only.**

PowerMeter is the embedded measurement and desktop instrumentation subsystem of the [Open Power 65 project](https://github.com/OSHE-Github/open-power-65), developed through the Open Source Hardware Enterprise (OSHE). Its intended purpose is to observe AC and DC electrical quantities and transmit measurements from an ESP32-C3 to a computer for live visualization, recording and analysis. The planned AC measurement device is the BL0940; the planned DC measurement device is the INA219.

The current software demonstrates the telemetry path using generated measurements. The BL0940 driver is incomplete and excluded from the active firmware build; physical AC/DC acquisition, calibration and measurement validation are not yet available. Values displayed by the dashboard must not be interpreted as actual electrical measurements. Interfaces and hardware designs may change before a stable release.

> [!WARNING]
> The planned AC circuitry involves hazardous mains voltage. This prototype has not been established as electrically safe, certified, or suitable for production or protective functions. Perform software development with a USB-powered development board disconnected from the mains circuitry. Hardware energization and testing require an approved laboratory procedure, appropriate equipment and qualified supervision. Dashboard alerts are informational only.

## 1. Repository organization

This document belongs at `Software/PowerMeter/README.md`. The wider repository contains hardware and supporting documentation as well as software.

```text
open-power-65/
├── README.md                       # Project overview
├── BoMs/                           # Bills of materials
├── Documentation/                  # Supporting design documentation
├── KiCad/                          # Hardware design files
├── Media/                          # Project media
└── Software/
    └── PowerMeter/
        ├── README.md               # This document
        ├── PowerMeterWorkSpace.code-workspace
        ├── ESP32_Firmware/
        │   ├── platformio.ini
        │   ├── CMakeLists.txt
        │   ├── dependencies.lock
        │   ├── sdkconfig.esp32-c3-devkitm-1
        │   ├── include/            # Interfaces and configuration
        │   ├── lib/                # Project libraries
        │   ├── src/
        │   │   ├── main.cpp
        │   │   ├── measureSimulator.cpp
        │   │   ├── BL0940_SPI.cpp
        │   │   ├── WiFiStation.cpp
        │   │   ├── WiFiAccessPoint.cpp
        │   │   ├── WebSocketClient.cpp
        │   │   ├── CMakeLists.txt
        │   │   └── idf_component.yml
        │   └── test/
        └── WebSocket_Server_GUI/
            └── powermeter_dashboard/
                ├── README.md
                ├── dashboard.py
                ├── protocol.py
                ├── server.py
                └── requirements.txt
```

The standalone legacy server, if present in a local checkout, is not required by the dashboard. Do not launch both servers on the same port.

Primary resources: [hardware](../../KiCad/), [design documentation](../../Documentation/), [BOMs](../../BoMs/), [firmware](ESP32_Firmware/), and [dashboard-specific instructions](WebSocket_Server_GUI/powermeter_dashboard/README.md).

## 2. System architecture

```mermaid
flowchart LR
    SIM[Measurement simulator] --> MT[ESP32 measurement task]
    TIMER[GPTimer interrupt] --> MT
    AC[BL0940 AC sensing - planned] -.-> MT
    DC[INA219 DC sensing - planned] -.-> MT
    MT --> Q[FreeRTOS frame queue]
    Q --> WS[ESP32 WebSocket client]
    WS -->|Wi-Fi / TCP 8080| SERVER[Python WebSocket server]
    SERVER --> DEC[Packet decoder]
    DEC --> GUI[Qt dashboard]
    GUI --> FFT[Waveform and FFT]
    GUI --> HIST[Measurement history and alerts]
    GUI --> CSV[CSV recording]
```

The firmware separates acquisition and transmission using FreeRTOS tasks and a ten-frame queue. A periodic GPTimer interrupt notifies the measurement task; the communication task consumes queued frames and sends them when a WebSocket connection is available. The desktop receiver runs an asyncio server in a separate thread and transfers decoded packets to the Qt UI through a bounded event queue. UI updates occur in the Qt thread, at approximately 30 refreshes per second.

| Module | Responsibility / current status |
| --- | --- |
| `main.cpp` | Initialization, timer, task scheduling, frame assembly and communication |
| `measureSimulator.cpp` | Synthetic waveform and scalar measurements |
| `BL0940_SPI.cpp` / `BL0940_SPI.h` | Draft register interface and conversion routines; not linked into current firmware |
| `Pin_Functionality_Definitions.h` | Pin assignments and compile-time network/mode settings |
| `WiFiStation.cpp` | Connection to an existing wireless network |
| `WiFiAccessPoint.cpp` | ESP32-hosted wireless network and client address tracking |
| `WebSocketClient.cpp` | Binary telemetry transport and reconnect configuration |
| `protocol.py` | Frame decoding, length and finite-value checks |
| `server.py` | Desktop receiver, connection events and queueing |
| `dashboard.py` | Measurements, plots, FFT, event logging, CSV and local alerts |

## 3. Build and run

### 3.1 Development dependencies

| Dependency | Version/configuration in the reviewed source |
| --- | --- |
| VS Code and PlatformIO | PlatformIO IDE extension or Core CLI; exact tested versions not yet recorded |
| PlatformIO platform | `espressif32` (not pinned in `platformio.ini`) |
| Build target | `esp32-c3-devkitm-1`, ESP-IDF, debug build |
| ESP-IDF | `6.1.0` in `dependencies.lock`; verify against the actual installed framework |
| `espressif/esp_websocket_client` | `1.8.0` in `dependencies.lock`; manifest allows any version |
| Python | Python 3.11 or 3.12 suggested for initial compatibility testing; exact tested interpreter not yet recorded |
| PySide6 | >= 6.7 |
| pyqtgraph | >= 0.13.7 |
| NumPy | >= 1.26 |
| websockets | >= 14.0 |
| Serial terminal | 115200 baud |

These are source-declared dependencies, not a verified clean-build environment. Retain the firmware lock file and record a known-working toolchain before changing version constraints. See Section 10 for reproducibility work.

### 3.2 Clone and open the workspace

Install [Git](https://git-scm.com/), [VS Code](https://code.visualstudio.com/), the [PlatformIO IDE extension](https://platformio.org/install/ide?install=vscode), and [Python](https://www.python.org/downloads/).

From PowerShell:

```powershell
git clone https://github.com/OSHE-Github/open-power-65.git
cd open-power-65/Software/PowerMeter
code PowerMeterWorkSpace.code-workspace
```

If the workspace does not resolve on your computer, open `ESP32_Firmware` as a standalone PlatformIO project and open the dashboard directory separately. The CLI commands below require `pio` on PATH (or the PlatformIO terminal in VS Code).

### 3.3 Build and flash firmware

Configure networking as described in Section 4 before building. Keep the mock acquisition enabled. Use an ESP32-C3 development board over USB; do not attach unvalidated mains circuitry.

```powershell
cd ESP32_Firmware
pio run -e esp32-c3-devkitm-1
pio device list
pio run -e esp32-c3-devkitm-1 -t upload
pio device monitor -b 115200
```

If auto-detection fails, specify the board's actual port with `--upload-port COMx` and `--port COMx` for upload and monitor respectively. Close the serial monitor before uploading if it holds the port. For a custom PCB, confirm the actual flash configuration, programming interface and pin assignments against the hardware revision before reuse of this board profile.

### 3.4 Start the desktop dashboard

From `Software/PowerMeter` (use a separate terminal):

```powershell
cd WebSocket_Server_GUI/powermeter_dashboard
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe dashboard.py
```

Substitute an installed compatible interpreter for `-3.12`. On Linux/macOS, the equivalent is `python3 -m venv .venv`, followed by `.venv/bin/python -m pip install -r requirements.txt` and `.venv/bin/python dashboard.py` (not yet verified on those platforms).

The dashboard starts its own WebSocket listener on TCP port 8080. No separate server command is needed. Allow inbound TCP 8080 on the trusted development network only. Do not disable the firewall or forward the port to the internet. After connection, expect a repeating sinusoid, five changing synthetic values, and an increasing packet count.

## 4. Network configuration

### 4.1 Current implementation

Network mode is selected at build time in `ESP32_Firmware/include/Pin_Functionality_Definitions.h` using `USESTA`. The inspected version selects access-point mode by default. Both modes use the ESP32 as the WebSocket **client**, and the PC as the WebSocket **server**. No internet connection is necessary when both endpoints can communicate locally.

**Access-point mode (`USESTA` false):**

1. Set a unique test SSID and WPA2 password locally in the active configuration. Use an 8–63 character password and a short SSID that fits the ESP-IDF configuration field.
2. Build and upload the firmware. Open the dashboard on the PC.
3. Join the ESP32's wireless network on the PC. The AP is configured for one connected station.
4. Check the serial monitor for the address assigned to the PC by the ESP32's DHCP server. The firmware uses that **PC address**, not the ESP32 gateway address, to construct the WebSocket endpoint.
5. Verify the dashboard indicates an active connection and incoming frames. If the PC changes its assigned address or reconnect fails, reset the ESP32 after reconnecting the PC.

**Station mode (`USESTA` true):**

1. Connect the PC and ESP32 to the same trusted 2.4 GHz-compatible network. Use a compatible personal Wi-Fi network; enterprise authentication and captive portals are not implemented.
2. Enter the test network SSID and password in the active configuration.
3. On the PC, run `ipconfig` and identify the IPv4 address of the connected network adapter.
4. In `ESP32_Firmware/src/main.cpp`, update the address passed to `snprintf` in the station-mode branch of `app_main()` to the PC's address. The separate URI constant near the top of the file is not the active endpoint.
5. Rebuild and upload the firmware, start the dashboard, and verify the connection. If DHCP changes the PC address, update the configuration and reflash, or arrange a DHCP reservation.

In both modes, the default port is 8080 and the receiver listens on all local interfaces. Change both endpoints together if using a different port. Current `ws://` traffic is not encrypted or application-authenticated; use an isolated development network and only one streaming meter. The protocol has no device identity and can mix multiple senders' measurements.

### 4.2 Required configuration cleanup (current-semester task)


Recommended implementation (not yet present in the reviewed source):

-Increase Refresh Frequencey in `dashboard.py`

## 5. Telemetry protocol

One binary WebSocket message contains 135 little-endian IEEE-754 binary32 floats (540 bytes), without an application-level header. `protocol.py` is the desktop definition of the current format.

| Float index (zero-based) | Field | Nominal unit |
| --- | --- | --- |
| 0–129 | Voltage waveform | Raw/uncalibrated units; simulated amplitude in present firmware |
| 130 | Internal temperature | °C |
| 131 | DC voltage | V |
| 132 | DC current | A |
| 133 | AC voltage RMS | V |
| 134 | AC current RMS | A |

Nominal timing: 7,800 samples/s, 130 samples/frame, 16.667 ms of sample intervals per frame, and approximately 60 frames/s. This corresponds to 32,400 payload bytes/s (259.2 kbit/s), excluding protocol overhead. The timer's 10 MHz clock and 166,660-count alarm generate about 60.0024 notifications/s, not individual ADC sample interrupts. Real sampling rate, acquisition continuity, jitter and timing remain unverified. The header's `SAMPLE_RATE` constant is currently inconsistent with the simulator and dashboard (78,000 versus 7,800); unify these before integrating acquisition.

The decoder rejects messages of incorrect size or containing NaN/infinite values. The frame has no device timestamp, sequence number, protocol version, calibration ID, source-mode indicator or validity flags. PC receive time is not a sensor sampling timestamp. Lost frames cannot be reconstructed or reliably counted using the present wire format.

Proposed next protocol revision: add a version, device ID, acquisition timestamp, sequence number, sampling rate, source mode (simulated/physical), validity/overflow flags and calibration reference; preserve integer register readings in a raw-data path. Document byte order, schema migration and compatibility tests before changing both endpoints.

## 6. Measurement algorithms

### 6.1 Implemented simulator

At startup, the mock generator fills the waveform buffer with a deterministic sinusoid and the firmware reuses this waveform in subsequent frames. With sample index `n` from 0 to 129:

```math
v[n]=169.72\sin(2\pi\,60n/7800)
```

Its theoretical RMS is approximately 120.01 in the same nominal units. The five scalar channels are independently generated with pseudorandom values, not derived from the waveform or physical sensors.

| Simulated scalar | Range produced by source code | Increment |
| --- | ---: | ---: |
| Internal temperature | 20.0–29.9 °C | 0.1 °C |
| DC voltage | 4.75–5.24 V | 0.01 V |
| DC current | 14.75–15.24 A | 0.01 A |
| AC voltage RMS | 119.50–120.49 V | 0.01 V |
| AC current RMS | 0.500–0.509 A | 0.001 A |

Ranges are test inputs, not instrument specifications. Some draft helper functions for power and efficiency exist but are not included in transmitted telemetry; they must not be treated as validated calculations. Return simulator scalars by value instead of a shared mutable pointer before using those helpers.

### 6.2 Implemented desktop processing

The live graph uses sample-relative time `t[n] = n / fs` (seconds). Its first and last sample are separated by 129/7800 s; the nominal 130-sample record duration is 130/7800 s. History uses PC receive timestamps, and large plotted histories may be subsampled for display. CSV records retain the full decoded frames processed by the UI.

The spectrum uses an unwindowed real FFT of the latest 130 values:

```math
X[k]=\sum_{n=0}^{N-1}v[n]e^{-j2\pi kn/N},\qquad f_k=k f_s/N
```

The displayed one-sided peak magnitude is `2|X[k]|/N`, except for DC and the Nyquist bin, which use `|X[k]|/N`. With `N=130` and `fs=7800 Hz`, there are 66 nonnegative-frequency bins (0–3900 Hz) spaced 60 Hz apart. No window or averaging is used; non-bin-centered signals suffer leakage, and bin spacing is not a claim of frequency-measurement accuracy. The FFT is not a power spectral density. The scalar displays directly show the received values with decimal formatting; no desktop calibration is applied.

### 6.3 Planned physical acquisition and conversion

The draft BL0940 driver contains nominal code-to-unit conversions and sign handling but does not implement the SPI transactions required to obtain the readings. Its initialization, constructor declaration, configuration, scaling constants and register formats must be completed/reviewed against the manufacturer's datasheet before linking and testing. The named `calibrate()` method calculates nominal conversion factors; it does not constitute experimental calibration.

The intended measurement model is as follows; these formulas are design references, not statements that the firmware currently calculates them:

| Quantity | Intended conversion / algorithm |
| --- | --- |
| AC instantaneous voltage/current | Decode signed BL0940 waveform register; apply verified voltage/current scale and offset appropriate to that register and hardware revision |
| AC RMS voltage/current | Decode the BL0940 RMS registers with their own verified scale/offset; alternatively compute `sqrt(sum(x[n]^2)/N)` over a specified sampling window for comparison |
| DC bus voltage | INA219 bus-voltage register code multiplied by its specified voltage step, after extracting data bits |
| DC current | Calibrated current register times configured current LSB, or shunt voltage divided by measured shunt resistance |
| DC power | `Vdc × Idc`, with voltage/current timing defined |
| AC active power (future) | BL0940 active-power register with verified scale, or mean of simultaneous voltage-current products; `Vrms × Irms` is apparent power, not generally active power |
| Efficiency (future) | Output active power divided by input active power; multiply by 100 for percent. Handle low/zero input and define direction/sign conventions. |
| Temperature | Identify the sensor and register, implement its documented conversion, and characterize offset and thermal lag |

For each physical channel, record register address/bit width, signedness, scaling equation, units, gain and offset, reference voltage, actual shunt/divider values, measurement range, update rate, filtering and invalid-data behavior. Verify conversions using known register test vectors and bench measurements. Keep calibration coefficients separate from the driver logic and associate them with the PCB revision/device.

## 7. Dashboard and access to measurement data

- **Live waveform:** latest frame, optional sample markers and display freeze. Freezing the plot does not stop acquisition or CSV recording.
- **History:** selectable scalar channel and time window; bounded in-memory history (about 30 minutes at nominal frame rate).
- **FFT:** latest frame's one-sided peak spectrum.
- **Device controls:** acquisition commands are disabled placeholders; local threshold alerts are available and rate-limited to approximately one per channel per 10 seconds. No hardware protection or control is implemented.
- **Event log:** connections, network/decoder errors and alerts.
- **CSV recording:** select a file using the recording button; stop recording to close the file before analysis.

The CSV contains a PC receive timestamp, five scalar values, and 130 waveform samples for each frame processed while recording (136 columns). Field order is `received_at`, `internal_temp`, `dc_voltage`, `dc_current`, `ac_v_rms`, `ac_i_rms`, then `waveform_000` through `waveform_129`. It is directly usable in Python, MATLAB or spreadsheet software.

This satisfies availability of unaggregated **simulated/transmitted waveform samples**, but not yet original physical sensor readings. The firmware discards frames when disconnected, queue insertion can fail, and the desktop queue may drop older events when full. CSV must not be described as lossless acquisition. For scientific use, add sequence numbers, dropped-frame counts, device timestamps, raw BL0940/INA219 codes, configuration and calibration metadata, and a dedicated logging path if sustained lossless capture is required. Preserve the original files separately from processed analysis outputs.

## 8. Troubleshooting and fault recovery

The following are developer recovery procedures for the current USB-powered prototype, not a validated consumer-device recovery mechanism.

| Symptom | Recovery procedure |
| --- | --- |
| Firmware build fails | Confirm the PlatformIO project root and selected environment; inspect the first compiler error; verify installed package versions and the lock file. Run `pio run -t clean`, then rebuild. |
| Upload fails / serial port unavailable | Close other serial applications, check USB data cable and correct COM port. For a supported ESP32-C3 development board, enter its documented download mode and upload again. |
| ESP32 waits for Wi-Fi | Check mode, credentials and compatible network; in AP mode join the ESP32 network; in STA mode confirm router availability. Correct configuration, reflash and restart. |
| Wi-Fi connected, no dashboard data | Check the PC address, TCP 8080, firewall and same-network reachability. Start only one receiver and restart the ESP32 if the address changed. |
| Dashboard reports server error | Close another application using 8080. On Windows inspect `Get-NetTCPConnection -LocalPort 8080 -ErrorAction SilentlyContinue`; relaunch the dashboard. Do not terminate unfamiliar processes blindly. |
| Invalid binary packets | Confirm sender and receiver use the same 540-byte format; check firmware version and decoder logs; rebuild matched versions. |
| Connection lost / device idle | Reconnect the network, confirm receiver is running and inspect serial/event logs. WebSocket automatic reconnect is configured with a 3-second interval; restart if recovery fails. |
| CSV write fails | Check free space, directory permissions and file access; choose another path and start recording again. Mark interrupted recordings as incomplete. |
| Persistent firmware configuration fault | Restore known-working local settings and reflash. If necessary, with the development board isolated from mains, use `pio run -t erase` then upload again. Erase removes flash contents including NVS and any saved calibration/configuration; back up what is needed first. |

At boot the firmware attempts to erase/reinitialize NVS for specific incompatible/full partition errors. It also logs some task and connection errors. The desktop decoder rejects invalid packets; the server catches connection/startup exceptions and CSV code handles several I/O failures. These are partial safeguards, not evidence of comprehensive fault handling.

### Near-term software fault fixes

The following can be addressed before physical measurement work begins:

| Source | Identified weakness | Proposed correction |
| --- | --- | --- |
| `main.cpp` | Queue creation unchecked; failed task creation logs but continues into timer startup | Check handles and both task return values. Do not start the timer if a required resource is unavailable; clean up and return or enter a logged safe state. |
| `main.cpp` | Nonblocking queue send result and WebSocket send result ignored | Increment explicit dropped-frame/send-failure counters; log at a controlled rate. Keep live data bounded rather than silently claiming continuous recording. |
| `main.cpp`, pin header | Contradictory rate constants; mock macro tested for existence rather than value | Use one rate definition and a numeric `MOCK_SAMPLES` flag with `#if`; make dashboard/firmware configuration agree. |
| `WiFiStation.cpp`, `main.cpp` | Infinite startup wait/retry without actionable failure state | Add a connection timeout, retry backoff and clear reason logging; allow a documented restart/reconfiguration path. |
| `WiFiAccessPoint.cpp` | Unbounded credential copies; DHCP hostname may be absent; stored client address can become stale | Validate field lengths, use bounded copies, handle missing hostname, synchronize event state and rebuild the endpoint after a new DHCP assignment. |
| `WebSocketClient.cpp` | Binary send treats any nonnegative result as success | Check the full expected byte count; distinguish timeout/partial send; keep retry behavior bounded. |
| `server.py` | Full event queue can discard status/log events and does not count dropped frames | Separate status and data or reserve capacity; track drops and safely handle concurrent queue-full conditions. |
| `dashboard.py` | Recording close/flush errors may not be handled on all paths; data can appear stale | Guard cleanup against I/O exceptions, report incomplete recordings, and visibly mark stale/simulated measurements. |

BL0940/INA219 communication failures, register checksums, sensor saturation, calibration validity and safe invalid-data handling belong to the next-semester hardware integration work. Do not present those as already implemented.

## 9. Measurement characterization and validation plan

**No experimentally established instrument resolution, accuracy, repeatability, uncertainty or drift is reported by this README.** The present simulator can verify numerical processing, not physical metrology.

### 9.1 Resolution versus accuracy

Resolution is the smallest distinguishable change under specified conditions. Accuracy is agreement with an appropriate reference. Display precision and digital register width alone establish neither effective resolution nor accuracy.

| Source | Nominal digital information (not measured system performance) |
| --- | --- |
| BL0940 | 20-bit signed waveform codes inside 24-bit registers; nominal waveform update rate 7.8 kHz (datasheet §2.1). Convert one code to input units using the verified channel-specific scale; assess usable resolution from noise and repeat measurements. |
| INA219 | Datasheet §7.5 lists a 12-bit basic ADC, 4 mV bus-register step and 10 µV shunt-register step. Nominal shunt-derived current step is `10 µV / Rshunt` in amperes; actual usable resolution depends on ADC mode, calibration, noise and shunt. |
| Dashboard | Temperature shown to two decimals; voltage/current to three decimals. These are formatting choices only. |
| FFT | 60 Hz bin spacing for present frame length, not electrical amplitude accuracy or instrument frequency accuracy. |

Before testing, record actual shunt values, divider ratio, gain tolerances, component temperature coefficients and sensor settings from the as-built PCB and relevant datasheet revisions. Do not substitute maximum IC ratings for validated meter operating ranges.

### 9.2 Accuracy against references (next semester)

Use a calibrated reference power analyzer/true-RMS instrument for AC and an appropriate calibrated DMM/current reference for DC; use a suitable temperature reference if temperature is reported as a physical measurement. Choose equipment and test setups approved for the electrical environment.

Test several points spanning the approved operating range, including low, mid and high points; use several load/power-factor conditions for AC active power when implemented. Compare simultaneous readings after settling. Record both the meter and reference readings, reference uncertainty, environmental conditions and PCB/firmware/calibration revisions. For each point calculate signed error `e = measured - reference`, absolute error and percentage error `100 e/reference` where the reference is meaningfully nonzero. For near-zero inputs report absolute error instead. Report the maximum observed error and tested range; define acceptance limits before testing.

### 9.3 Repeatability (next semester)

At fixed input, configuration and temperature, take repeated independent or appropriately spaced readings (a proposed starting point is 30 readings per condition). Record mean, sample standard deviation, range and number of observations. Repeat selected points after power cycles and report these separately from short-term repeatability. Avoid treating many transmissions of an unchanged sensor register as independent measurements.

### 9.4 Drift (next semester)

At stable reference input, record cold-start/warm-up behavior, longer-duration change at constant conditions, and changes across the safe intended temperature range. Include board temperature where available, supply conditions and elapsed time. Report offset/gain changes, drift rate (e.g. units/hour), and temperature dependence (e.g. ppm/°C where meaningful). Repeat calibration after a suitable interval to assess longer-term change/aging. Duration and temperature points should be chosen after the operating range and safety constraints are established. An IC datasheet's temperature coefficients are useful planning inputs but not a measured system drift result.

### 9.5 Uncertainty budget (start now; complete next semester)

| Contributor | Likely effect | Evidence needed |
| --- | --- | --- |
| AC divider tolerance and temperature coefficient | Voltage gain error and drift | As-built resistor values, datasheets and thermal tests |
| AC/DC shunt tolerance, self-heating and temperature coefficient | Current gain error and load-dependent drift | Measured resistance, rated tolerances, test temperature/load |
| Metering IC offset, gain, noise, quantization and reference | Channel error and effective resolution | IC specifications, configured mode and bench results |
| Analog filters and timing/phase alignment | Waveform amplitude/phase and active power error | Circuit transfer function and measured timing/phase |
| Sampling clock and software scheduling | Time/frequency error, missing or repeated samples | Measured sample timing and sequence counts |
| Calibration reference and fixture | Reference/connection uncertainty | Instrument calibration records, test configuration |
| Data transfer and recording | Missing, stale or mixed readings | Frame sequence, source/validity flags and drop counters |

For a measurement model `y=f(x1,...,xm)`, combine independent standard uncertainties using `u_c = sqrt(sum((∂f/∂xi × ui)^2))`; account for covariance when inputs are correlated. Document distributions, assumptions and coverage factor if expanded uncertainty is reported. Data loss is generally a data-validity issue and should not be hidden in an amplitude uncertainty estimate.

Suggested record fields: test ID, PCB revision/serial, firmware commit, calibration ID, channel, setpoint, reference reading/unit/uncertainty, meter reading, raw code, timestamp, temperature, supply, acquisition settings, validity flag, and operator notes. Store raw results under a clearly named validation directory in `Documentation/` with a report linking the dataset. This path is a proposal, not an existing verified test report.

## 10. Requirements status and development roadmap

Status labels refer to the inspected source before this README is installed: **partial** = some supporting evidence exists; **open** = no adequate evidence yet; **documentable now** = this README supplies relevant instructions/design information, subject to verification in a clean environment. None implies certification or compliance with a named standard. The requirement wording below is a concise paraphrase of the supplied project requirements.

| Requirement | Status and evidence | Work to close / target |
| --- | --- | --- |
| Document network configuration | Partial; mode code and brief desktop connection notes exist | Add Section 4; test AP and STA setup from clean checkout. **Now.** |
| Document recovery from common configuration/software faults | Partial; logs, reconnect and NVS recovery exist | Add Section 8; run recovery smoke tests and record outcomes. **Now** for developer recovery; consumer-facing provisioning/reset later. |
| Document transformations from measurements to reported values | Partial; simulator and decoder/FFT are inspectable | Section 6 documents active processing. Verify physical register conversions and calibration equations **next semester**. |
| Provide original/raw measurement data when practical | Partial; CSV exposes all processed received floats | Test CSV now; add real register codes, metadata and frame-loss tracking **during acquisition integration**. |
| Characterize drift | Open; no verified physical characterization | Identify relevant components and prepare tests now; perform warm-up, time and temperature measurements **next semester**. |
| Characterize resolution independently of accuracy | Partial; format and nominal sensor specifications can be documented | Calculate nominal physical LSBs after checking board parameters, then measure noise/effective resolution **next semester**. |
| Characterize uncertainty | Open for system-level results | Prepare contributor list and component specification budget now; quantify and validate **next semester**. |
| Characterize accuracy against reference | Open | Reference selection, approved ranges, error measurements and report **next semester**. |
| Experimentally characterize repeatability | Open | Repeated fixed-input tests and statistical report **next semester**. |
| New developer can build and run | Partial; dashboard instructions and firmware config exist | Sections 3–4 supply the complete intended workflow; verify by independent clean build/flash/run. **Now.** |
| Document dependencies and versions | Partial; firmware lock and Python minimums exist | Record exact working PlatformIO Core/platform/framework/compiler/Python/package versions. **Now.** |
| Pin or control breaking dependencies | Partial; firmware component lock exists, but platform is floating and Python ranges are open-ended | Pin tested platform and component versions and create dashboard environment lock; retest from scratch. **Now.** |
| Separate user/site configuration | Open; credential and IP literals embedded in source | Rotate exposed secrets, implement ignored template-based configuration, centralize host/port. **Now, priority.** |
| Handle expected failures without uncontrolled crashes/undefined behavior | Partial; receiver validation and reconnect/error handling exist | Address current network/task/queue/I/O issues and exercise failures **now**; sensor faults **next semester**. |
| Root repository overview and documentation navigation | Partial; root description exists but insufficient detail | Add root overview, status and links to this README and hardware/design documentation. **Now.** |
| License and attribution included directly in repository | Open/not verified; no license visible in inspected root listing | Confirm OSHE policy/ownership, commit approved license text(s) and applicable attribution/third-party notices. **Now**, subject to maintainer approval. |

### 10.1 Current-semester closeout checklist

- [ ] Rotate any real Wi-Fi credentials exposed by tracked files/history. Coordinate removal from shared history and tags; do not force-push independently.
- [ ] Add this README and update the root README with an overview and documentation links.
- [ ] Separate network configuration as in Section 4.2; verify the private file is ignored and a new checkout can be configured using the template.
- [ ] On a known-working developer machine, capture `pio --version`, `pio pkg list -e esp32-c3-devkitm-1` and the compiler/framework versions reported by the build. Record `python --version` in the dashboard virtual environment and `python -m pip freeze` using that same interpreter.
- [ ] Pin the working `espressif32` platform in `platformio.ini`, constrain the tested WebSocket component version in `idf_component.yml`, retain `dependencies.lock` and create a dashboard `requirements-lock.txt` from a clean working venv. Verify with `python -m pip install -r requirements-lock.txt` in a fresh venv. Do not invent version numbers before testing.
- [ ] Fix startup resource checks, rate/flag inconsistency, Wi-Fi configuration validation, packet loss visibility and UI stale/simulation labeling (Section 8).
- [ ] Run the smoke tests below and save evidence in `Documentation/`. Have a second developer repeat build and setup instructions from a fresh clone.
- [ ] Obtain OSHE approval for licensing and add the actual license text(s) and required attributions to the repository.

### 10.2 Low-cost tests possible without a physical meter

| Test | Expected result |
| --- | --- |
| Clean firmware build and upload to USB development board | Build succeeds with recorded versions; serial startup messages are visible |
| AP and STA connections, separately | Dashboard connects to correct PC endpoint; frames arrive |
| Known simulator waveform | 130 samples, peak near 169.72, FFT peak at 60 Hz, numerical RMS near 120.01 |
| Decoder valid frame, wrong length, NaN/Inf | Valid frame decoded; malformed/nonfinite frames rejected without crashing |
| Incorrect credentials or unavailable network | Actionable log/timeout after fixes; corrected configuration and restart restore operation |
| Stop/restart dashboard or disconnect Wi-Fi | Disconnect indicated; automatic reconnect or documented restart recovers |
| Port occupied | Receiver reports startup failure; relaunch after freeing port recovers |
| CSV start/stop and invalid destination | Valid CSV with 136 columns; failed open/write reported; no uncontrolled crash |
| Sustained stream/overload | Frame and drop counts visible after fixes; no unbounded memory growth |

For a decoder-only smoke test, run from the dashboard directory using its virtual environment (no ESP32 needed):

```powershell
.\.venv\Scripts\python.exe -c "import struct; from protocol import decode_packet; p=decode_packet(struct.pack('<135f', *range(135))); assert len(p.waveform)==130 and p.measurements['ac_i_rms']==134; print('Decoder smoke test passed')"
```

This command is a proposed test, not a recorded test result. Add automated unit tests for invalid lengths, non-finite values and known FFT values; record results against the exact commit tested.

### 10.3 Next-semester priorities

1. Review the PCB and approved laboratory bring-up procedure; verify low-voltage sections and isolation design before any mains testing.
2. Complete BL0940 SPI initialization and read/write, checksum handling, register conversions and error reporting; implement INA219 acquisition and calibration. Integrate through the existing measurement task without conflating mock and real data.
3. Verify physical sample timing and frame assembly; implement raw readings, per-frame timing/identity/validity and logging counters. Document the revised protocol and conversion equations.
4. Measure nominal/effective resolution, reference accuracy, repeatability, uncertainty and drift according to Section 9; archive raw datasets and reports.
5. Verify fault detection for communication/sensor failures and recovery; add runtime configuration, authenticated control or encrypted transport if the intended use warrants them.
6. Define acceptance criteria and release only after the applicable hardware/software and documentation tests pass. A Git alpha tag is a development milestone, not a certification or evidence of metrology performance.

## 11. Licensing, attribution and references

@TODO

Technical references:

- [Shanghai Belling BL0940 datasheet, V1.2](https://www.belling.com.cn/media/file_object/bel_product/BL0940/datasheet/BL0940_V1.2_en.pdf) — waveform registers and update rate (§2.1), RMS/power/energy and SPI protocol.
- [Texas Instruments INA219 datasheet, SBOS448G](https://www.ti.com/lit/ds/symlink/ina219.pdf) — electrical characteristics (§7.5), register formats, calibration and conversion.
- [PlatformIO documentation](https://docs.platformio.org/) and [ESP-IDF ESP32-C3 documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c3/) — development environment and firmware APIs.
- [ESP WebSocket Client component](https://components.espressif.com/components/espressif/esp_websocket_client), [NumPy FFT documentation](https://numpy.org/doc/stable/reference/routines.fft.html), [Qt for Python](https://doc.qt.io/qtforpython-6/), [pyqtgraph](https://pyqtgraph.readthedocs.io/) and [websockets](https://websockets.readthedocs.io/) — software dependency references.
- [GitHub guidance on removing sensitive data](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/removing-sensitive-data-from-a-repository).

Source review: public `main` source files and dependency manifests inspected 2026-12-08. Hardware design directories and laboratory documentation were not fully retrievable during this review; consult the actual KiCad files and approved test records before asserting hardware properties. Build, flash and physical measurements were not executed as part of this documentation review.
