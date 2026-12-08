"""PowerMeter desktop dashboard: measurement, waveform, history, FFT, CSV, alerts.

Run: python dashboard.py
Dependencies: PySide6, pyqtgraph, numpy, websockets
"""
import csv
from collections import deque
from datetime import datetime
from pathlib import Path
import queue
import sys
import time

import numpy as np
import pyqtgraph as pg
from PySide6.QtCore import Qt, QTimer
from PySide6.QtWidgets import (
    QApplication, QCheckBox, QComboBox, QDoubleSpinBox, QFileDialog,
    QFrame, QGridLayout, QGroupBox, QHBoxLayout, QLabel, QMainWindow,
    QMessageBox, QPushButton, QSplitter, QTabWidget, QTextEdit,
    QVBoxLayout, QWidget,
)

from protocol import MEASUREMENT_KEYS, SAMPLE_RATE_HZ, WAVEFORM_SAMPLES
from server import MeterServer

DISPLAY = {
    'internal_temp': ('Internal temperature', '°C', 2),
    'dc_voltage': ('DC voltage', 'V', 3),
    'dc_current': ('DC current', 'A', 3),
    'ac_v_rms': ('AC voltage RMS', 'V', 3),
    'ac_i_rms': ('AC current RMS', 'A', 3),
}
COLORS = {'bg': '#0b1220', 'panel': '#141e2d', 'border': '#2a3a50',
          'text': '#edf3fb', 'muted': '#92a6bd', 'cyan': '#35c6dc',
          'green': '#58d4a0', 'yellow': '#f8c465', 'red': '#ff7c85'}


class ValueCard(QFrame):
    def __init__(self, label, unit, precision):
        super().__init__()
        self.unit, self.precision = unit, precision
        self.setObjectName('valueCard')
        box = QVBoxLayout(self)
        box.setContentsMargins(17, 14, 17, 14)
        box.setSpacing(7)
        heading = QLabel(label.upper())
        heading.setObjectName('cardHeading')
        box.addWidget(heading)
        self.value = QLabel('—')
        self.value.setObjectName('cardValue')
        box.addWidget(self.value)
        self.setMinimumHeight(105)

    def update_value(self, v):
        self.value.setText(f'{v:,.{self.precision}f}  {self.unit}')


class Dashboard(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle('PowerMeter | Live Instrument Dashboard')
        self.resize(1370, 900)
        self.events = queue.Queue(maxsize=4096)
        self.server = MeterServer(self.events)
        self.last_packet = None
        self.last_arrival = None
        self.packet_total = 0
        self.history = deque(maxlen=60 * 60 * 30)  # 30 minutes at ~60 packets/s
        self.history_zero = None
        self.csv_writer = None
        self.csv_file = None
        self.record_count = 0
        self.freeze_waveform = False
        self.last_alert = {}
        self.last_ui_update = 0.0
        self.make_ui()
        self.server.start()
        self.timer = QTimer(self)
        self.timer.timeout.connect(self.pump_events)
        self.timer.start(33)  # about 30 graphical refreshes per second
        self.health_timer = QTimer(self)
        self.health_timer.timeout.connect(self.update_connection_age)
        self.health_timer.start(500)

    def make_ui(self):
        central = QWidget()
        self.setCentralWidget(central)
        outer = QVBoxLayout(central)
        outer.setContentsMargins(22, 20, 22, 18)
        outer.setSpacing(15)

        top = QHBoxLayout()
        titles = QVBoxLayout()
        h = QLabel('PowerMeter')
        h.setObjectName('appTitle')
        titles.addWidget(h)
        sub = QLabel('LIVE POWER & SENSOR INSTRUMENTATION  /  ESP32 TELEMETRY')
        sub.setObjectName('subTitle')
        titles.addWidget(sub)
        top.addLayout(titles)
        top.addStretch(1)
        self.link_label = QLabel('●  WAITING FOR DEVICE')
        self.link_label.setObjectName('status')
        top.addWidget(self.link_label)
        outer.addLayout(top)

        strip = QHBoxLayout()
        self.server_status = QLabel('Starting server…')
        self.clients_status = QLabel('Devices: 0')
        self.packet_status = QLabel('Packets: 0')
        self.age_status = QLabel('Last packet: —')
        for lab in (self.server_status, self.clients_status, self.packet_status, self.age_status):
            lab.setObjectName('metricSmall')
            strip.addWidget(lab)
        strip.addStretch(1)
        outer.addLayout(strip)

        metrics = QGridLayout()
        metrics.setHorizontalSpacing(12)
        metrics.setVerticalSpacing(12)
        self.cards = {}
        for i, key in enumerate(MEASUREMENT_KEYS):
            label, unit, precision = DISPLAY[key]
            card = ValueCard(label, unit, precision)
            self.cards[key] = card
            metrics.addWidget(card, 0, i)
        outer.addLayout(metrics)

        self.tabs = QTabWidget()
        outer.addWidget(self.tabs, 1)
        self.build_live_tab()
        self.build_history_tab()
        self.build_fft_tab()
        self.build_control_tab()
        self.build_log_tab()

        footer = QHBoxLayout()
        self.record_button = QPushButton('●  Start CSV recording')
        self.record_button.clicked.connect(self.toggle_record)
        footer.addWidget(self.record_button)
        self.record_label = QLabel('Not recording')
        self.record_label.setObjectName('subTitle')
        footer.addWidget(self.record_label)
        footer.addStretch(1)
        self.rate_label = QLabel('7,800 Sa/s  •  130 samples/frame  •  540 bytes/packet')
        self.rate_label.setObjectName('subTitle')
        footer.addWidget(self.rate_label)
        outer.addLayout(footer)
        self.apply_theme()

    def new_plot(self, ylabel, xlabel):
        p = pg.PlotWidget(background=COLORS['panel'])
        p.setLabel('left', ylabel, color=COLORS['muted'])
        p.setLabel('bottom', xlabel, color=COLORS['muted'])
        p.showGrid(x=True, y=True, alpha=0.19)
        p.getAxis('left').setTextPen(COLORS['muted'])
        p.getAxis('bottom').setTextPen(COLORS['muted'])
        p.setMouseEnabled(x=True, y=True)
        return p

    def build_live_tab(self):
        w = QWidget()
        layout = QVBoxLayout(w)
        tools = QHBoxLayout()
        tools.addWidget(QLabel('Waveform · latest 130 samples'))
        tools.addStretch(1)
        self.points_check = QCheckBox('Show samples')
        self.points_check.setChecked(True)
        self.points_check.stateChanged.connect(self.redraw_live)
        tools.addWidget(self.points_check)
        self.freeze_button = QPushButton('Freeze display')
        self.freeze_button.setCheckable(True)
        self.freeze_button.toggled.connect(self.set_freeze)
        tools.addWidget(self.freeze_button)
        layout.addLayout(tools)
        self.wave_plot = self.new_plot('Amplitude (raw units)', 'Time (ms)')
        self.wave_plot.setXRange(0, (WAVEFORM_SAMPLES - 1) / SAMPLE_RATE_HZ * 1000, padding=0)
        self.wave_line = self.wave_plot.plot(pen=pg.mkPen(COLORS['cyan'], width=2))
        layout.addWidget(self.wave_plot, 1)
        self.wave_note = QLabel('Waiting for a waveform. One packet = 130 uniformly spaced samples (~16.67 ms).')
        self.wave_note.setObjectName('subTitle')
        layout.addWidget(self.wave_note)
        self.tabs.addTab(w, 'Live waveform')

    def build_history_tab(self):
        w = QWidget()
        layout = QVBoxLayout(w)
        line = QHBoxLayout()
        line.addWidget(QLabel('Measurement history'))
        line.addStretch(1)
        line.addWidget(QLabel('Channel'))
        self.history_channel = QComboBox()
        for key in MEASUREMENT_KEYS:
            self.history_channel.addItem(DISPLAY[key][0], key)
        self.history_channel.setCurrentIndex(3)
        self.history_channel.currentIndexChanged.connect(self.redraw_history)
        line.addWidget(self.history_channel)
        line.addWidget(QLabel('Window'))
        self.history_window = QComboBox()
        for name, seconds in [('30 seconds', 30), ('2 minutes', 120), ('10 minutes', 600), ('All in memory', 0)]:
            self.history_window.addItem(name, seconds)
        self.history_window.setCurrentIndex(1)
        self.history_window.currentIndexChanged.connect(self.redraw_history)
        line.addWidget(self.history_window)
        layout.addLayout(line)
        self.history_plot = self.new_plot('Measurement', 'Elapsed time (s)')
        self.history_curve = self.history_plot.plot(pen=pg.mkPen(COLORS['green'], width=2))
        layout.addWidget(self.history_plot, 1)
        self.tabs.addTab(w, 'History')

    def build_fft_tab(self):
        w = QWidget()
        layout = QVBoxLayout(w)
        layout.addWidget(QLabel('Magnitude spectrum · FFT of the latest waveform'))
        self.fft_plot = self.new_plot('Peak amplitude (raw units)', 'Frequency (Hz)')
        self.fft_curve = self.fft_plot.plot(pen=pg.mkPen(COLORS['yellow'], width=2), symbol='o', symbolSize=5)
        layout.addWidget(self.fft_plot, 1)
        self.fft_note = QLabel('130 samples @ 7,800 Sa/s → 60 Hz bin spacing. No window, one-sided peak amplitude.')
        self.fft_note.setObjectName('subTitle')
        layout.addWidget(self.fft_note)
        self.tabs.addTab(w, 'FFT spectrum')

    def build_control_tab(self):
        w = QWidget()
        layout = QVBoxLayout(w)
        layout.addWidget(QLabel('Device command center'))
        explain = QLabel('Read-only preview. The ESP32 firmware does not yet implement a command protocol.\n'
                         'These controls are intentionally disabled rather than pretending to change the hardware.')
        explain.setObjectName('subTitle')
        explain.setWordWrap(True)
        layout.addWidget(explain)
        grp = QGroupBox('Future acquisition controls')
        grid = QGridLayout(grp)
        planned = [
            ('Measurement mode', ['All measurements', 'AC waveform only', 'DC only', 'Temperature only']),
            ('Waveform sample rate', ['7,800 Sa/s', '15,600 Sa/s', 'Custom…']),
            ('Stream state', ['Streaming', 'Paused']),
        ]
        for i, (name, choices) in enumerate(planned):
            grid.addWidget(QLabel(name), i, 0)
            cb = QComboBox()
            cb.addItems(choices)
            cb.setEnabled(False)
            grid.addWidget(cb, i, 1)
        layout.addWidget(grp)
        alerts = QGroupBox('Local dashboard alerts (active)')
        a = QGridLayout(alerts)
        self.alert_enabled = QCheckBox('Enable alerts')
        self.alert_enabled.setChecked(False)
        a.addWidget(self.alert_enabled, 0, 0, 1, 2)
        self.thresholds = {}
        for i, key in enumerate(MEASUREMENT_KEYS, start=1):
            a.addWidget(QLabel(DISPLAY[key][0] + ' maximum'), i, 0)
            spin = QDoubleSpinBox()
            spin.setRange(-1e9, 1e9)
            spin.setDecimals(3)
            spin.setValue(1000.0)
            spin.setSuffix(' ' + DISPLAY[key][1])
            self.thresholds[key] = spin
            a.addWidget(spin, i, 1)
        layout.addWidget(alerts)
        layout.addStretch(1)
        self.tabs.addTab(w, 'Device controls')

    def build_log_tab(self):
        w = QWidget()
        layout = QVBoxLayout(w)
        self.log_box = QTextEdit()
        self.log_box.setReadOnly(True)
        layout.addWidget(self.log_box)
        clear = QPushButton('Clear log')
        clear.clicked.connect(self.log_box.clear)
        layout.addWidget(clear, alignment=Qt.AlignRight)
        self.tabs.addTab(w, 'Event log')

    def apply_theme(self):
        self.setStyleSheet(f'''
            QMainWindow, QWidget {{ background: {COLORS['bg']}; color: {COLORS['text']}; font: 10pt "Segoe UI"; }}
            QLabel#appTitle {{ font-size: 25pt; font-weight: 700; }}
            QLabel#subTitle {{ color: {COLORS['muted']}; font-size: 9pt; }}
            QLabel#metricSmall {{ color: {COLORS['muted']}; padding-right: 22px; }}
            QLabel#status {{ color: {COLORS['yellow']}; font-weight: 700; padding: 10px 16px;
                border-radius: 8px; background: {COLORS['panel']}; }}
            QFrame#valueCard {{ border: 1px solid {COLORS['border']}; border-radius: 10px;
                background-color: {COLORS['panel']}; }}
            QLabel#cardHeading {{ border: none; background: transparent; color: {COLORS['muted']}; font-size: 9pt; }}
            QLabel#cardValue {{ border: none; background: transparent; font-size: 19pt; font-weight: 650; }}
            QTabWidget::pane {{ background: {COLORS['panel']}; border: 1px solid {COLORS['border']}; border-radius: 8px; }}
            QTabBar::tab {{ background: {COLORS['bg']}; padding: 11px 17px; color: {COLORS['muted']}; }}
            QTabBar::tab:selected {{ background: {COLORS['panel']}; color: {COLORS['cyan']}; border-bottom: 2px solid {COLORS['cyan']}; }}
            QPushButton, QComboBox, QDoubleSpinBox {{ background: {COLORS['panel']}; color: {COLORS['text']};
                border: 1px solid {COLORS['border']}; border-radius: 7px; padding: 7px 11px; }}
            QPushButton:hover {{ border-color: {COLORS['cyan']}; }}
            QPushButton:checked {{ color: {COLORS['yellow']}; }}
            QGroupBox {{ border: 1px solid {COLORS['border']}; border-radius: 8px; padding: 16px; margin-top: 10px; }}
            QGroupBox::title {{ subcontrol-origin: margin; left: 12px; padding: 0 6px; }}
            QTextEdit {{ background: {COLORS['panel']}; border: 1px solid {COLORS['border']}; }}
        ''')

    def log(self, text):
        self.log_box.append(f'[{datetime.now():%H:%M:%S}] {text}')
        if self.log_box.document().blockCount() > 500:
            cursor = self.log_box.textCursor()
            cursor.movePosition(cursor.MoveOperation.Start)
            cursor.select(cursor.SelectionType.BlockUnderCursor)
            cursor.removeSelectedText()

    def pump_events(self):
        newest = None
        events_processed = 0
        while events_processed < 500:
            try:
                kind, data = self.events.get_nowait()
            except queue.Empty:
                break
            events_processed += 1
            if kind == 'packet':
                newest = data
                self.packet_total += 1
                self.last_arrival = time.monotonic()
                stamp = data.received_at.timestamp()
                if self.history_zero is None:
                    self.history_zero = stamp
                self.history.append((stamp - self.history_zero, data.measurements))
                self.write_csv(data)
                self.check_alerts(data)
            elif kind == 'clients':
                self.clients_status.setText(f'Devices: {data}')
                self.link_label.setText('●  CONNECTED' if data else '●  WAITING FOR DEVICE')
                self.link_label.setStyleSheet(f'color: {COLORS["green"] if data else COLORS["yellow"]};')
            elif kind == 'status':
                self.server_status.setText(data)
            elif kind == 'log':
                self.log(data)
        if newest is not None:
            self.last_packet = newest
            self.packet_status.setText(f'Packets: {self.packet_total:,}')
            for key, value in newest.measurements.items():
                self.cards[key].update_value(value)
            if not self.freeze_waveform:
                self.redraw_live()
                self.redraw_fft()
            self.redraw_history()

    def set_freeze(self, frozen):
        self.freeze_waveform = frozen
        self.freeze_button.setText('Resume display' if frozen else 'Freeze display')
        if not frozen:
            self.redraw_live()
            self.redraw_fft()

    def redraw_live(self):
        if self.last_packet is None or self.freeze_waveform:
            return
        y = np.asarray(self.last_packet.waveform)
        x = np.arange(len(y)) / SAMPLE_RATE_HZ * 1000.0
        if self.points_check.isChecked():
            self.wave_line.setData(x, y, pen=pg.mkPen(COLORS['cyan'], width=2),
                                   symbol='o', symbolSize=4, symbolBrush=COLORS['cyan'], symbolPen=None)
        else:
            self.wave_line.setData(x, y, pen=pg.mkPen(COLORS['cyan'], width=2), symbol=None)
        self.wave_note.setText(f'130 samples • {1000 / SAMPLE_RATE_HZ:.4f} ms between samples • received {self.last_packet.received_at:%H:%M:%S.%f}'[:-3])

    def redraw_history(self):
        if not self.history:
            return
        key = self.history_channel.currentData()
        window_s = self.history_window.currentData()
        latest_t = self.history[-1][0]
        selected = [(t, d[key]) for t, d in self.history if not window_s or t >= latest_t - window_s]
        if len(selected) > 3000:
            step = max(1, len(selected) // 3000)
            selected = selected[::step]
        xs, ys = zip(*selected)
        self.history_curve.setData(xs, ys)
        self.history_plot.setLabel('left', DISPLAY[key][0] + ' (' + DISPLAY[key][1] + ')')

    def redraw_fft(self):
        if self.last_packet is None or self.freeze_waveform:
            return
        values = np.asarray(self.last_packet.waveform, dtype=float)
        magnitude = np.abs(np.fft.rfft(values)) * (2.0 / len(values))
        magnitude[0] *= 0.5
        if len(values) % 2 == 0:
            magnitude[-1] *= 0.5
        frequencies = np.fft.rfftfreq(len(values), d=1.0 / SAMPLE_RATE_HZ)
        self.fft_curve.setData(frequencies, magnitude)

    def update_connection_age(self):
        if self.last_arrival is not None:
            age = time.monotonic() - self.last_arrival
            self.age_status.setText(f'Last packet: {age:.1f}s ago')
            if age > 3 and self.server.clients:
                self.link_label.setText('●  DEVICE IDLE')
                self.link_label.setStyleSheet(f'color: {COLORS["yellow"]};')
            elif age <= 3 and self.server.clients:
                self.link_label.setText('●  STREAMING')
                self.link_label.setStyleSheet(f'color: {COLORS["green"]};')

    def check_alerts(self, packet):
        if not self.alert_enabled.isChecked():
            return
        now = time.monotonic()
        for key, value in packet.measurements.items():
            if value > self.thresholds[key].value() and now - self.last_alert.get(key, -100) > 10:
                self.last_alert[key] = now
                self.log(f'ALERT: {DISPLAY[key][0]} {value:.3f} exceeded {self.thresholds[key].value():.3f}')

    def toggle_record(self):
        if self.csv_file is not None:
            self.stop_recording()
            return
        filename, _ = QFileDialog.getSaveFileName(self, 'Save raw measurements',
            str(Path.home() / f'powermeter_{datetime.now():%Y%m%d_%H%M%S}.csv'), 'CSV (*.csv)')
        if not filename:
            return
        try:
            self.csv_file = open(filename, 'w', newline='', encoding='utf-8')
            self.csv_writer = csv.writer(self.csv_file)
            self.csv_writer.writerow(['received_at', *MEASUREMENT_KEYS,
                                      *(f'waveform_{i:03d}' for i in range(WAVEFORM_SAMPLES))])
            self.record_count = 0
            self.record_button.setText('■  Stop CSV recording')
            self.record_label.setText(f'Recording: {Path(filename).name}')
            self.log(f'CSV recording started: {filename}')
        except OSError as exc:
            self.csv_file = None
            QMessageBox.critical(self, 'Cannot start recording', str(exc))

    def write_csv(self, packet):
        if self.csv_writer is None:
            return
        try:
            self.csv_writer.writerow([packet.received_at.isoformat(timespec='milliseconds'),
                                      *(packet.measurements[key] for key in MEASUREMENT_KEYS),
                                      *packet.waveform])
            self.record_count += 1
            if self.record_count % 60 == 0:
                self.csv_file.flush()
        except OSError as exc:
            self.log(f'CSV write error: {exc}')
            self.stop_recording()

    def stop_recording(self):
        if self.csv_file is None:
            return
        self.csv_file.close()
        self.csv_file = None
        self.csv_writer = None
        self.record_button.setText('●  Start CSV recording')
        self.record_label.setText(f'Saved {self.record_count:,} packets')
        self.log(f'CSV recording stopped: {self.record_count:,} packets saved')

    def closeEvent(self, event):
        self.timer.stop()
        self.health_timer.stop()
        self.stop_recording()
        self.server.stop()
        super().closeEvent(event)


def main():
    app = QApplication(sys.argv)
    pg.setConfigOptions(antialias=True)
    win = Dashboard()
    win.show()
    sys.exit(app.exec())

if __name__ == '__main__':
    main()
