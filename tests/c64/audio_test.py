"""Run the full C64 audio host suite from the original test entry point."""
from pathlib import Path
import runpy

runpy.run_path(str(Path(__file__).with_name("audio_host_test.py")), run_name="__main__")
