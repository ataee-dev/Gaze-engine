"""Reproduce the 8 s Vesper showcase with game audio, NumPy and FFmpeg."""
from pathlib import Path
import subprocess
import sys
import wave
import numpy as np

app, work, movie = map(lambda arg: Path(arg).resolve(), sys.argv[1:])
work.mkdir(parents=True, exist_ok=True)
shots = [
    "--meters 560 --seconds 4 --hour 16.3",
    "--meters 1060 --seconds 3.2 --hour 10 --weather rain --no-hud --camera 7",
    "--meters 405 --seconds 4 --hour 12 --weather snow --no-hud --camera 1",
    "--meters 415 --seconds 4.3 --hour 16 --no-hud --camera 7",
]
take = work / "combined-take"
take.mkdir()
(take / "fps.txt").write_text("20")
clips = []
for i, options in enumerate(shots):
    folder = work / f"shot{i + 1}"
    audio = take / f"{i}.wav"
    cmd = [app, "--demo", "--fps", "20", "--frames", "40", *options.split()]
    if not folder.exists():
        subprocess.run([*cmd, "--capture", folder, "--size", "960", "540"], check=True)
    subprocess.run([*cmd, "--wav", audio], check=True)
    for n in range(40):
        target = take / f"frame-{40*i+n:06}.png"
        target.hardlink_to(folder / f"frame-{n:06}.png")
    with wave.open(str(audio), "rb") as f:
        samples = np.frombuffer(f.readframes(96000), dtype="<i2").astype(float)
    if len(samples) != 96000 or np.max(np.abs(samples)) < 100:
        raise ValueError("Incomplete audio")
    samples[-2000:] *= np.linspace(1., 0., 2000)
    clips.append(samples)
mix = np.concatenate(clips)
mix[-12000:] *= np.linspace(1., 0., 12000)
sound = take / "race.wav"
with wave.open(str(sound), "wb") as out:
    out.setparams((1, 2, 48000, 0, "NONE", "NONE"))
    out.writeframes(mix.astype("<i2").tobytes())
subprocess.run([sys.executable, Path(__file__).with_name("movie.py"), take, movie, "--audio", sound], check=True)
