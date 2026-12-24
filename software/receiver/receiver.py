"""Local push-to-talk receiver. No keyboard injection or persistent audio files."""
import argparse
import asyncio
import json
from pathlib import Path
import subprocess
import tempfile
import wave

from websockets.asyncio.server import serve

LIMIT = 120 * 16000 * 2
KEYS = {"up", "down", "left", "right", "enter", "escape", "tab", "space",
        "backspace", "delete", "home", "end", "pageup", "pagedown"}


def transcribe(audio, model):
    if model is None:
        return f"[{len(audio) / 32000:.2f} s received]"
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "speech.wav"
        with wave.open(str(path), "wb") as out:
            out.setparams((1, 2, 16000, 0, "NONE", ""))
            out.writeframes(audio)
        result = subprocess.run(
            ["whisper-cli", "-m", str(model), "-f", str(path), "-nt", "-np"],
            capture_output=True, text=True, check=True, timeout=90)
        return result.stdout.strip()


async def receive(ws, model=None):
    if ws.request.path != "/ws/stream":
        await ws.close(1008, "Expected /ws/stream")
        return
    audio = None
    async for data in ws:
        if isinstance(data, bytes):
            if audio is not None:
                if len(audio) + len(data) > LIMIT:
                    await ws.close(1009, "Recording too long")
                    return
                audio.extend(data)
            continue
        try:
            frame = json.loads(data)
        except ValueError:
            continue
        if not isinstance(frame, dict):
            continue
        kind = frame.get("type")
        if kind == "utterance_start":
            audio = bytearray()
        elif kind == "utterance_end" and audio is not None:
            try:
                text = await asyncio.to_thread(transcribe, audio, model)
                print("Transcript" if model else "Audio check", repr(text), flush=True)
                reply = {"type": "final", "text": text} if text else {"type": "dropped"}
            except (OSError, subprocess.SubprocessError, UnicodeError):
                reply = {"type": "error", "detail": "Check whisper-cli and local model"}
            audio = None
            await ws.send(json.dumps(reply, ensure_ascii=False))
        elif kind == "key":
            key, mods = frame.get("key"), frame.get("modifiers", [])
            valid = isinstance(key, str) and key in KEYS and (
                mods == [] or (mods == ["ctrl"] and key == "backspace"))
            if valid:
                print("Key", "+".join([*mods, key]), flush=True)
            await ws.send(json.dumps({"type": "key_ack" if valid else "key_error",
                                      "id": frame.get("id"), "key": key}))


async def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", default="127.0.0.1")
    parser.add_argument("--model", type=Path, help="Local whisper.cpp model")
    args = parser.parse_args()
    if args.model and not args.model.is_file():
        parser.error("Model file missing")
    async with serve(lambda ws: receive(ws, args.model), args.bind, 8790,
                     origins=[None], max_size=65536) as server:
        print("Listening on", args.bind, "port 8790", flush=True)
        await server.serve_forever()


if __name__ == "__main__":
    asyncio.run(main())
