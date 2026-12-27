"""The pause between two frames of a script that prints a picture. In a desk window (WWDOS_PACE) the desk waits, by its own clock
(app/script_view.cpp); in a terminal the script sleeps."""
import os
import sys
import time


def pause(seconds):
    if os.environ.get("WWDOS_PACE"):
        sys.stdout.write(f"\x1d{round(seconds * 1000)}\n")
        sys.stdout.flush()
    else:
        time.sleep(seconds)
