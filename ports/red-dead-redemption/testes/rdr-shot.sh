#!/bin/bash
set -eu
ffmpeg -v error -f rawvideo -pixel_format rgba -video_size 1280x720 -i /tmp/hdshot.raw -frames:v 1 -c:v bmp -y /home/ark/rdr-codex-0YcsIe/frame.bmp
systemctl is-active emulationstation
pgrep -x rdloader || true

