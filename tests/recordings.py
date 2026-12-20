"""Encode then independently decode all synthetic outputs. Requires FFmpeg."""
from array import array
from pathlib import Path
import subprocess
import sys

host, folder = sys.argv[1:]
for mode in ("both", "audio", "video"):
    prefix = Path(folder) / mode
    subprocess.run([host, mode, prefix], check=True)
    ff = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-nostdin"]
    movie = prefix.with_suffix(".mkv")
    subprocess.run(ff + [
        "-y", "-f", "rawvideo", "-pix_fmt", "gray", "-video_size", "160x90",
        "-framerate", "50", "-i", prefix.with_suffix(".gray"),
        "-f", "f32le", "-ar", "48000", "-ac", "1", "-i", prefix.with_suffix(".pcm"),
        "-c:v", "ffv1", "-c:a", "pcm_f32le", movie
    ], check=True)
    pixels = subprocess.check_output(ff + ["-i", movie, "-f", "rawvideo", "-pix_fmt", "gray", "-"])
    samples = array("f", subprocess.check_output(ff + ["-i", movie, "-f", "f32le", "-"]))
    assert len(pixels) == 300 * 14400 and len(samples) == 288000

    def passing(t):
        return 950 <= t < 2120 or 3650 <= t < 4490 or 5650 <= t

    for t in range(0, 6000, 20):
        i = t // 20 * 14400
        expected = 255 if mode == "audio" and 2000 <= t < 2700 else 90
        if mode != "audio" and not passing(t):
            expected = 0
        assert pixels[i:i + 14400] == bytes([expected]) * 14400, (mode, t, "video")
    for t in range(0, 6000, 10):
        block = samples[t * 48:(t + 10) * 48]
        expected = .8 if mode == "video" and 2000 <= t < 2700 else .2
        if mode != "video" and not passing(t):
            assert all(x == 0 for x in block), (mode, t, "silence")
        else:
            assert abs(max(block) - expected) < .00001, (mode, t, "audio")
    print(f"PASS {mode} | 300 frames, 288000 samples | 120 ms detection lag, 350 ms outage")
    # Use decoded values for the offline inspection view.
    if mode == "both":
        readings = {}
    readings[mode] = {
        "picture": [pixels[i] for i in range(0, len(pixels), 14400)],
        "sound": [round(max(samples[i:i + 480]), 3) for i in range(0, len(samples), 480)]
    }

import json
page = Path(__file__).with_name("review.html.in").read_text(encoding="utf-8")
Path(folder, "Review.html").write_text(page.replace("__READINGS__", json.dumps(readings)), encoding="utf-8")
