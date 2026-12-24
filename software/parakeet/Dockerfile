FROM nvcr.io/nvidia/nemo:26.06
ENV PYTHONUNBUFFERED=1 PYTHONDONTWRITEBYTECODE=1 HF_HOME=/models/huggingface NEMO_CACHE_DIR=/models/nemo
WORKDIR /opt/pressscribe
# Match the NGC PyTorch/CUDA build instead of installing a mismatched audio wheel.
RUN python -m pip install --no-cache-dir 'nemo-toolkit[asr]==3.0.0' 'websockets==16.1.1' \
 && python -m pip install --no-cache-dir --no-build-isolation --no-deps --force-reinstall \
    'git+https://github.com/pytorch/audio.git@v2.11.0' \
 && python -c 'import torchaudio, nemo.collections.asr, websockets.asyncio.server'
COPY server.py .
EXPOSE 8790
CMD ["python", "server.py"]
