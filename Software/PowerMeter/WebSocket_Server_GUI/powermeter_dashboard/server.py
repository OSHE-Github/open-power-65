"""Async WebSocket receiver in its own thread; UI never touches network objects."""
import asyncio
import queue
import threading
from websockets.asyncio.server import serve
from protocol import decode_packet

HOST = '0.0.0.0'
PORT = 8080

class MeterServer:
    def __init__(self, events: queue.Queue):
        self.events = events
        self.loop = None
        self.stop_event = None
        self.thread = None
        self.clients = set()
        self.total_packets = 0
        self.rejected_packets = 0

    def emit(self, kind, data):
        # Keep critical status events; if UI falls behind, drop older measurement
        # events so the oscilloscope stays close to real time.
        try:
            self.events.put_nowait((kind, data))
        except queue.Full:
            if kind == 'packet':
                try:
                    self.events.get_nowait()
                    self.events.put_nowait((kind, data))
                except queue.Empty:
                    pass

    async def handle_client(self, websocket):
        self.clients.add(websocket)
        address = str(websocket.remote_address)
        self.emit('clients', len(self.clients))
        self.emit('log', f'Connected: {address}')
        try:
            async for message in websocket:
                if isinstance(message, bytes):
                    try:
                        packet = decode_packet(message)
                    except ValueError as exc:
                        self.rejected_packets += 1
                        # Limit log noise from a device repeatedly sending bad packets.
                        if self.rejected_packets <= 5 or self.rejected_packets % 100 == 0:
                            self.emit('log', f'Invalid binary packet: {exc}')
                        continue
                    self.total_packets += 1
                    self.emit('packet', packet)
                else:
                    self.emit('log', f'ESP32: {message[:250]}')
                    await websocket.send('Message received!')
        except Exception as exc:
            self.emit('log', f'Connection error: {exc}')
        finally:
            self.clients.discard(websocket)
            self.emit('clients', len(self.clients))
            self.emit('log', f'Disconnected: {address}')

    async def run(self):
        self.loop = asyncio.get_running_loop()
        self.stop_event = asyncio.Event()
        try:
            async with serve(self.handle_client, HOST, PORT, max_size=2**20):
                self.emit('status', f'Listening on 0.0.0.0:{PORT}')
                await self.stop_event.wait()
        except Exception as exc:
            self.emit('status', 'Server error')
            self.emit('log', f'Cannot start WebSocket server: {exc}')
        finally:
            self.emit('status', 'Stopped')

    def start(self):
        self.thread = threading.Thread(target=lambda: asyncio.run(self.run()), daemon=True)
        self.thread.start()

    def stop(self):
        if self.loop is not None and self.stop_event is not None and self.loop.is_running():
            self.loop.call_soon_threadsafe(self.stop_event.set)
        if self.thread is not None and self.thread.is_alive():
            self.thread.join(timeout=1.5)
