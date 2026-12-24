"""PressScribe's single-purpose Wi-Fi push-to-talk server."""
import asyncio
import json
import os
import tempfile
import threading
import urllib.request
import wave
from pathlib import Path

from websockets.asyncio.server import serve
from websockets.exceptions import ConnectionClosed

MODEL = "nvidia/parakeet-tdt-0.6b-v2"
KEYS = {"up", "down", "left", "right", "enter", "escape", "tab", "space",
        "backspace", "delete", "home", "end", "pageup", "pagedown"}
MAX_BYTES = 120 * 16000 * 2


def load_transcriber():
    import torch
    from nemo.collections.asr.models import ASRModel

    if not torch.cuda.is_available():
        raise RuntimeError("Parakeet requires an NVIDIA GPU in this container")
    model = ASRModel.from_pretrained(MODEL).cuda().eval()
    lock = threading.Lock()

    def transcribe(pcm):
        with lock, tempfile.TemporaryDirectory() as folder, torch.inference_mode():
            path = Path(folder) / "phrase.wav"
            with wave.open(str(path), "wb") as audio:
                audio.setparams((1, 2, 16000, 0, "NONE", ""))
                audio.writeframes(pcm)
            result = model.transcribe(audio=[str(path)], batch_size=1,
                                      timestamps=False, verbose=False)
            while isinstance(result, (list, tuple)):
                if not result:
                    return ""
                result = result[0]
            return (result if isinstance(result, str) else result.text).strip()
    return transcribe


def relay(route, body):
    base = os.getenv("DESKHOP_RELAY_URL", "").rstrip("/")
    if not base:
        return False
    request = urllib.request.Request(
        f"{base}/deskhop/{route}", data=json.dumps(body).encode(),
        headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(request, timeout=2) as response:
            return 200 <= response.status < 300
    except (OSError, ValueError):
        return False  # A timeout can occur after delivery. Never retry a key.


async def stream(ws, transcribe, send=relay):
    if ws.request.path != "/ws/stream":
        await ws.close(1008, "Expected /ws/stream")
        return
    pcm = None
    async for raw in ws:
        if isinstance(raw, bytes):
            if pcm is not None:
                if len(pcm) + len(raw) > MAX_BYTES:
                    await ws.close(1009, "Phrase too long")
                    return
                pcm.extend(raw)
            continue
        try:
            frame = json.loads(raw)
        except ValueError:
            continue
        if not isinstance(frame, dict):
            continue
        kind = frame.get("type")
        if kind == "utterance_start":
            pcm = bytearray()
        elif kind == "session_stop":
            pcm = None
        elif kind == "utterance_end" and pcm is not None:
            audio, pcm = pcm, None
            try:
                text = await asyncio.to_thread(transcribe, audio) if audio else ""
            except Exception:
                await ws.send(json.dumps({"type": "error", "detail": "Transcription failed"}))
                continue
            if not text:
                await ws.send('{"type":"dropped"}')
                continue
            forwarded = await asyncio.to_thread(send, "send", {"text": text})
            await ws.send(json.dumps({"type": "final", "text": text,
                                      "forwarded": forwarded}, ensure_ascii=False))
        elif kind == "key":
            key, mods = frame.get("key"), frame.get("modifiers", [])
            valid = isinstance(key, str) and key in KEYS and (
                mods == [] or (key == "backspace" and mods == ["ctrl"]))
            ok = valid and await asyncio.to_thread(send, "key", {"key": key, "modifiers": mods})
            await ws.send(json.dumps({"type": "key_ack" if ok else "key_error",
                                      "id": frame.get("id"), "key": key if valid else None}))


async def main():
    transcribe = load_transcriber()

    async def handle(ws):
        try:
            await stream(ws, transcribe)
        except ConnectionClosed:
            pass

    async with serve(handle, "0.0.0.0", 8790, origins=[None], max_size=65536) as server:
        print("Parakeet ready on /ws/stream", flush=True)
        await server.serve_forever()


if __name__ == "__main__":
    asyncio.run(main())
