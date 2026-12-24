# Local Parakeet server

One container accepts the handheld’s push-to-talk audio and three control keys on `/ws/stream`. NVIDIA NeMo runs `nvidia/parakeet-tdt-0.6b-v2` locally on a CUDA GPU. The model is English-only. The server buffers a phrase until release. It returns a final transcript to the device, with optional forwarding to a separate desktop relay.

## Start locally

Use Docker Compose with GPU support, a compatible NVIDIA driver and the NVIDIA Container Toolkit. The build pulls the NVIDIA NeMo image from NGC and builds torchaudio against its PyTorch installation. Ensure Docker has registry access. The first launch downloads the model to a named volume. No weights or credentials are bundled.

From the repository root:

```sh
cd software/parakeet
docker compose config -q
docker compose up --build
```

Wait for **Parakeet ready on /ws/stream**. The default binding is `127.0.0.1:8790`. Stop the reference receiver or any other service using that port first. Stop this stack with `docker compose down`. The model volume survives restarts.

## Connect the ESP32-S3

The transport is unencrypted and unauthenticated. Use a trusted isolated network and restrict inbound traffic to the handheld. Never expose the service to the internet. To allow the handheld, select the computer’s LAN address explicitly. Replace the documentation address below in both places.

```sh
BIND_IP=192.0.2.10 docker compose up
```

Set `PRESS_SERVER` to `"http://192.0.2.10:8790"` in the ignored firmware header, then follow the [firmware steps](../README.md#firmware). Keep push-to-talk enabled. The firmware adds the WebSocket path. Speak while holding Mic and release to finish. This service does not expose a browser app, configuration relay, history or device log API.

## Optional keyboard forwarding

Leave `DESKHOP_RELAY_URL` unset for transcription only. To type into [Codex](../../docs/codex.md) or another focused app, provide a trusted HTTP relay reachable **from the container**, enable its keyboard sender and select the intended DeskHop host. The relay and keyboard hardware are separate from this container. Do not use the ESP32-C3 TCP port as the HTTP URL.

```sh
BIND_IP=192.0.2.10 DESKHOP_RELAY_URL=http://relay.example:8080 docker compose up
```

| Event | Request to the relay |
| --- | --- |
| Final transcript | `POST /deskhop/send` with `{"text":"Example phrase"}` |
| Enter | `POST /deskhop/key` with `{"key":"enter","modifiers":[]}` |
| Enter + Down | `POST /deskhop/key` with `{"key":"backspace","modifiers":["ctrl"]}` |

The relay must return a 2xx status on acceptance. A final response includes `forwarded`. Keys receive `key_ack` or `key_error`. A failed request is never retried automatically. An acknowledgement cannot verify the focused window. Test in a blank document first.

## Scope and tests

The server accepts mono signed 16-bit little-endian PCM at 16 kHz between `utterance_start` and `utterance_end`, capped at 120 seconds. It uses a temporary WAV on the container’s memory-backed temporary filesystem. It does not maintain transcript history. A configured relay or the destination application may store text.

Run `python -m unittest -v` here with the [receiver dependency](../receiver/requirements.txt) installed. The tests use synthetic bytes, a stand-in for the model and a mock relay. They need no GPU and issue no real keystrokes.
