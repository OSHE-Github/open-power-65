# Documentation

</div>

> [!CAUTION]
> ### ⚠️ HIGH VOLTAGE HAZARD ⚠️
>
> OpenPower-65 contains **mains-connected power electronics operating at potentially lethal AC & DC voltages**.
>
> This project is provided for **educational and research purposes only** and is currently **under active development**. The hardware has not been certified or approved to any electrical safety standards and should not be considered safe for unattended, commercial, or consumer use.
>
> Only individuals familiar with the hazards of working with line-voltage power electronics should attempt construction, testing, troubleshooting, or modification.
>
> **Always follow proper electrical safety procedures and assume exposed conductors may be energized. Build and operate at your own risk.**

> [!Note]
> **Current Project Status:** *Under Development / Design Files Generated (Fall 2026)*

## Documentation Contents
| Document | Description |
|---|---|
| [Research/](/research/) | Research Reports |
| [Software/](/Software/) | Documentation on Software for Power Monitor |
| Testing | In-Progress |

## Design Overview
OpenPower-65 consists of two complete AC-DC converter implementations that share a common USB-C Power Delivery and power monitoring platform. Builders may construct either the GaN or Silicon variant depending on component availability, budget, educational goals, or personal interest. The GaN converter prioritizes modern high-efficiency design techniques and higher power density, while the Silicon converter emphasizes accessibility, proven architecture, and traditional power electronics design methodologies. A common USB-C PD and measurement platform allows direct comparison of both converter technologies under identical operating conditions while simultaneously providing that data to the user.

## GaN AC-DC 65W Design
The Gallium Nitride (GaN) implementation of OpenPower-65 serves as the project's modern high-performance power conversion platform. GaN devices are capable of switching at significantly higher frequencies than conventional silicon power MOSFETs while maintaining lower switching losses, enabling smaller magnetic components, increased power density, and improved efficiency. Rather than optimizing solely for performance, the goal of OpenPower-65 was to create a fully open-source and reproducible GaN charger that students, hobbyists, and engineers can study, modify, and build themselves.

After evaluating several potential controller platforms, we selected the Texas Instruments UCG28846 controller and the UCG28846DREVM-151 evaluation module as the foundation of the final design. While several alternative solutions offered excellent performance, the UCG28846 consistently scored highest in the areas most important to an educational open-source project: extensive documentation, complete reference designs, available transformer design information, and practical manufacturability. The final OpenPower-65 GaN implementation remains largely based on the original TI reference design, with modifications made to improve hand assembly and debugging. Many passive components were upsized to 0603 packages or larger to make soldering and rework more accessible for makers, students, and low-volume prototype builds. The original USB-C Power Delivery implementation from the reference design was intentionally omitted in favor of a dedicated standalone USB-C PD controller selected for both designs.

Final Design Selection:
- Controller: TI UCG28846
- Reference Design: UCG28846DREVM-151
- Topology: Quasi-Resonant Flyback Converter
- Input Range: Universal AC Input
- Output Power: 65 W USB-C PD
- Design Modifications:
  - Standalone USB-C PD controller integration
  - Upsized passive components (0603 or larger)
  - Layout adjustments for improved assembly and debugging
- Primary Selection Factors:
  - Comprehensive documentation
  - Available transformer design parameters
  - Existing proven reference design
  - Ease of hand assembly
  - Educational reproducibility

## Silicon AC-DC 60W Design
In addition to the GaN design, OpenPower-65 includes a silicon-based converter implementation. This design serves as a comparison platform, allowing efficiency, thermal performance, component cost, complexity, and manufacturability to be evaluated between traditional silicon technology and newer GaN-based solutions. By developing both power stages around a similar USB-C Power Delivery ecosystem, the project provides a practical demonstration of the tradeoffs associated with different semiconductor technologies.

The silicon implementation is based primarily on Texas Instruments' PMP11451 reference design, a universal-input isolated flyback converter utilizing the UCC28740 flyback controller. Although the original reference design is specified for approximately 60 W output rather than the project's nominal 65 W target, we elected to retain the PMP11451 architecture due to its available test report documentation, published bill of materials, complete schematic, and proven operation. Accepting a small reduction in maximum power output provided a substantially lower-risk development path while preserving the project's educational objectives. One challenge associated with both implementations, usually more of an issue with the GaN design, is transformer sourcing, as obtaining compatible magnetics can be more difficult than sourcing standard semiconductor components. For this reason, transformer availability may influence whether builders choose the silicon or GaN version of the project.

Final Design Selection:
- Controller: TI UCC28740
- Reference Design: TI PMP11451
- Topology: Isolated Flyback Converter
- Input Range: 85 - 265 VAC
- Output Power: 60 W USB-C PD
- Design Modifications:
  - Retained original PMP11451 architecture
  - Accepted slight reduction from nominal 65 W target
  - Integrated with project-standard USB-C PD subsystem
- Primary Selection Factors:
  - Published schematic and BOM
  - Proven reference design
  - Potentially Lower implementation risk
  - Strong educational value
  - Available documentation and analysis

## USB-C Power Delivery Controller
The USB-C Power Delivery subsystem provides the interface between the power converter and connected devices. While standard USB-C implementations can support up to 15 W, OpenPower-65 requires full USB Power Delivery capability to support laptop charging and higher-power applications. The controller is responsible for negotiating voltage and current profiles with connected devices while maintaining interoperability with modern USB-C PD equipment.

Multiple USB-C PD controllers were evaluated during development, including the TPS25762-Q1, TPS26741E-Q1, and STUSB4761. The TPS25762-Q1 initially provided the highest technical score due to its integrated functionality and monitoring capabilities; however, sourcing difficulties ultimately removed it from consideration. The STUSB4761 was selected because it remained readily available, provided all required USB PD functionality, offered a simple implementation, and included thorough design documentation. The relatively low pin count and reduced complexity also aligned well with the project's open-source and educational objectives, reducing barriers to assembly and troubleshooting.

Final Design Selection:
- Controller: STMicroelectronics STUSB4761
- USB Specification: USB Power Delivery 3.0
- Maximum Supported Power: 100 W
- OpenPower-65 Target Power: Up to 65 W
- Primary Selection Factors:
  - Component availability
  - Simplicity
  - Documentation quality
  - Ease of integration
  - Low component count

## Power Monitoring & Measurement
A major differentiator of OpenPower-65 is the inclusion of an integrated measurement and visualization subsystem. Unlike commercial USB-C chargers that typically provide little insight into their operation, OpenPower-65 was designed to expose both AC input and DC output behavior to users. This allows builders to observe efficiency, power consumption, waveform behavior, and operating characteristics while comparing the performance of different power conversion technologies.

The final monitoring architecture uses the BL0940 metering IC for AC-side measurements and waveform acquisition, combined with an INA219B power monitor for DC-side voltage, current, and power measurements. To safely separate the mains-referenced AC metering circuitry from the low-voltage digital electronics, communications cross an isolation barrier using the ISO6742 digital isolator from the ISO674x family. An ESP32-C3-MINI-1 module collects and processes measurement data before transmitting results wirelessly to a host computer for visualization. This architecture was selected because it provides both waveform access and power monitoring while minimizing firmware complexity and maintaining safe electrical isolation between system domains.

Final Design Selection:
- AC Measurement IC: BL0940
- DC Measurement IC: INA219B
- Digital Isolator: ISO6742
- Wireless MCU: ESP32-C3-MINI-1
- AC Auxiliary Supply: MP150-Based Non-Isolated Supply
- Features:
  - AC voltage, current, and power monitoring
  - DC voltage, current, and power monitoring
  - AC waveform acquisition
  - Wireless visualization
  - Isolated communication interface
- Primary Selection Factors:
  - Educational visibility into system operation
  - Waveform access
  - Low firmware complexity
  - Electrical isolation
  - Wireless communication

---

AI Use Notice: *AI was used in the drafting of this condensed readme document but it's information was solely based on the additionally provided documents in this documentation folder.*


