# Documentation

</div>

## Design Overview
OpenPower-65 consists of two complete AC-DC converter implementations that share a common USB-C Power Delivery and power monitoring platform. Builders may construct either the GaN or Silicon variant depending on component availability, budget, educational goals, or personal interest. The GaN converter prioritizes modern high-efficiency design techniques and higher power density, while the Silicon converter emphasizes accessibility, proven architecture, and traditional power electronics design methodologies. A common USB-C PD and measurement platform allows direct comparison of both converter technologies under identical operating conditions while simultaneously providing that data to the user.

### GaN AC-DC 65W Design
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

### Silicon AC-DC 60W Design
The ...
