"""No GPU, network service or keyboard is required for these tests."""
import json
import unittest
from unittest.mock import patch

from websockets.asyncio.client import connect
from websockets.asyncio.server import serve

from server import relay, stream


class Protocol(unittest.IsolatedAsyncioTestCase):
    async def test_push_to_talk_and_correction(self):
        sent = []

        def recognize(pcm):
            return "sample" if pcm == bytes(1280) else ""

        def capture(route, body):
            sent.append((route, body))
            return True

        async with serve(lambda ws: stream(ws, recognize, capture), "127.0.0.1", 0) as host:
            port = host.sockets[0].getsockname()[1]
            async with connect(f"ws://127.0.0.1:{port}/ws/stream", proxy=None) as ws:
                await ws.send(bytes(1280))  # Discard audio outside a phrase.
                await ws.send('{"type":"session_start"}')
                await ws.send('{"type":"utterance_start"}')
                await ws.send(bytes(1280))
                await ws.send('{"type":"utterance_end"}')
                await ws.send('{"type":"session_stop"}')
                self.assertEqual(json.loads(await ws.recv()),
                                 {"type": "final", "text": "sample", "forwarded": True})
                for key, expected in [("backspace", "key_ack"), ("enter", "key_error")]:
                    await ws.send(json.dumps({"type": "key", "id": 7, "key": key,
                                              "modifiers": ["ctrl"]}))
                    self.assertEqual(json.loads(await ws.recv())["type"], expected)
                await ws.send('{"type":"utterance_start"}')
                await ws.send('{"type":"utterance_end"}')
                self.assertEqual(json.loads(await ws.recv()), {"type": "dropped"})
        self.assertEqual(sent, [("send", {"text": "sample"}),
                                ("key", {"key": "backspace", "modifiers": ["ctrl"]})])

    def test_relay_is_opt_in_and_does_not_retry(self):
        with patch("urllib.request.urlopen") as post:
            with patch.dict("os.environ", {"DESKHOP_RELAY_URL": ""}):
                self.assertFalse(relay("send", {"text": "sample"}))
                post.assert_not_called()
            with patch.dict("os.environ", {"DESKHOP_RELAY_URL": "http://relay.example/"}):
                post.return_value.__enter__.return_value.status = 200
                self.assertTrue(relay("send", {"text": "sample"}))
                self.assertEqual(post.call_args.args[0].full_url, "http://relay.example/deskhop/send")
                post.side_effect = TimeoutError()
                self.assertFalse(relay("key", {"key": "enter", "modifiers": []}))
                self.assertEqual(post.call_count, 2)
