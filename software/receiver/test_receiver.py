import json
import unittest
from websockets.asyncio.client import connect
from websockets.asyncio.server import serve
from receiver import receive


class StreamTest(unittest.IsolatedAsyncioTestCase):
    async def test_press_to_talk_and_chord(self):
        async with serve(receive, '127.0.0.1', 0) as server:
            port = server.sockets[0].getsockname()[1]
            async with connect(f'ws://127.0.0.1:{port}/ws/stream', proxy=None) as ws:
                for event in ('session_start', 'utterance_start'):
                    await ws.send(json.dumps({'type': event}))
                await ws.send(bytes(1280))
                await ws.send('{"type":"utterance_end"}')
                await ws.send('{"type":"session_stop"}')
                self.assertEqual(json.loads(await ws.recv()),
                                 {'type': 'final', 'text': '[0.04 s received]'})
                for key, expected in [('backspace', 'key_ack'), ('up', 'key_error')]:
                    await ws.send(json.dumps({'type': 'key', 'id': 1, 'key': key,
                                              'modifiers': ['ctrl']}))
                    self.assertEqual(json.loads(await ws.recv()),
                                     {'type': expected, 'id': 1, 'key': key})
