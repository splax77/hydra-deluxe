"""Tests for watch_window.py's report label for the marker notes.

No game: the notes are the real Window Map layout from probe_songs.py, laid
out again under the patched gap, and the window samples are synthetic, one
per note, because the label only needs the window to change.
"""

from __future__ import annotations

import os
import sys
import unittest
from unittest import mock

_HERE = os.path.dirname(os.path.abspath(__file__))
_REPO_ROOT = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
if _REPO_ROOT not in sys.path:
    sys.path.insert(0, _REPO_ROOT)

from tools.ch_probe import probe_songs as P  # noqa: E402
from tools.ch_probe.experiments import watch_window as WW  # noqa: E402


def _marker_label(lines: list[str]) -> str:
    found = [line for line in lines if line.startswith("Marker notes (")]
    if len(found) != 1:
        raise AssertionError(f"expected one marker label line, got {found!r}")
    return found[0]


class MarkerLabelTest(unittest.TestCase):
    def test_label_shows_the_marker_gap_constant(self):
        # A gap the real constant does not hold, so a label that kept its own
        # number would fail here.
        patched_gap = P.MARKER_GAP_MS + 7
        with mock.patch.object(P, "MARKER_GAP_MS", patched_gap):
            notes = P.manifest("x", P.window_map().notes)["notes"]
            # The window changes at every note, so the report gets past its
            # "never changed" early return and prints the marker line.
            samples = [WW.Sample(0.0, 0.0, 0, 0.0)] + [
                WW.Sample(float(n["time_ms"]), float(i + 1), 0, 0.0)
                for i, n in enumerate(notes)]
            label = _marker_label(WW.window_report(samples, notes))
        self.assertTrue(label.startswith(f"Marker notes ({patched_gap} ms gaps): "),
                        label)


if __name__ == "__main__":
    unittest.main()
