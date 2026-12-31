"""Encode one Gaze Studio PNG take with optional audio and switchable captions."""
import argparse
from pathlib import Path
import subprocess
cli=argparse.ArgumentParser()
cli.add_argument("take",type=Path)
cli.add_argument("output",type=Path)
cli.add_argument("--audio",type=Path)
a=cli.parse_args()
fps=int((a.take/"fps.txt").read_text())
frames=sorted(a.take.glob("frame-*.png"))
if not frames or fps<1 or fps>120 or any(f.name!=f"frame-{n:06}.png" for n,f in enumerate(frames)):
    cli.error("Invalid or incomplete frame sequence")
args=["ffmpeg","-v","error","-n","-framerate",str(fps),"-i",str(a.take/"frame-%06d.png")]
sub=a.take/"captions.srt"
if a.audio:args+=["-i",str(a.audio)]
if sub.exists() and sub.stat().st_size:args+=["-i",str(sub),"-c:s","mov_text"]
args+=["-t",str(len(frames)/fps),"-vf","pad=ceil(iw/2)*2:ceil(ih/2)*2","-c:v","libx264","-crf","16","-pix_fmt","yuv420p","-c:a","aac","-movflags","+faststart",str(a.output)]
subprocess.run(args,check=True)
