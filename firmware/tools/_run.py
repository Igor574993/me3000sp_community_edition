"""t.cmd dispatcher: _run.py <tool> args... (keeps all arguments, commas included)."""
import runpy
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
tool = here / (sys.argv[1] + ".py")
sys.argv = [str(tool)] + sys.argv[2:]
runpy.run_path(str(tool), run_name="__main__")
