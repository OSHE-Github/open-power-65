"""Wire format shared by the live receiver and the dashboard.

Exactly 135 little-endian float32 values, without a header:
  [0:130]   voltage waveform
  [130:135] internal temp, DC voltage, DC current, AC V RMS, AC I RMS
"""
from dataclasses import dataclass
from datetime import datetime
import math
import struct

SAMPLE_RATE_HZ = 7800.0
WAVEFORM_SAMPLES = 130
MEASUREMENT_KEYS = ('internal_temp', 'dc_voltage', 'dc_current', 'ac_v_rms', 'ac_i_rms')
PACKET_FORMAT = '<135f'
PACKET_BYTES = struct.calcsize(PACKET_FORMAT)

@dataclass(frozen=True)
class MeasurementPacket:
    received_at: datetime
    waveform: tuple[float, ...]
    measurements: dict[str, float]


def decode_packet(message: bytes) -> MeasurementPacket:
    if len(message) != PACKET_BYTES:
        raise ValueError(f'Expected {PACKET_BYTES} bytes; got {len(message)}')
    values = struct.unpack(PACKET_FORMAT, message)
    if not all(math.isfinite(value) for value in values):
        raise ValueError('Packet contains a non-finite float')
    return MeasurementPacket(
        received_at=datetime.now(),
        waveform=values[:WAVEFORM_SAMPLES],
        measurements=dict(zip(MEASUREMENT_KEYS, values[WAVEFORM_SAMPLES:])),
    )
