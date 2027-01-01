import io
import json
import unittest
from unittest.mock import patch

from soak_board import measure


def sample(ms, **changes):
    data = dict(state=1, now_ms=ms, remaining_ms=100000 - ms, since_activity_ms=ms,
                network=True, presence=False, clock_synced=True, busy=False,
                state_write_failed=False, accelerated=False, forward_id="")
    data.update(changes)
    return data


class SoakTests(unittest.TestCase):
    def run_samples(self, events, times, duration=2):
        log = io.StringIO()
        with patch("soak_board.stream", return_value=iter(events)), \
                patch("soak_board.time.monotonic", side_effect=times), patch("builtins.print"):
            measure(None, duration, log)
        return list(map(json.loads, log.getvalue().splitlines()))

    def test_requires_full_duration_on_both_clocks(self):
        rows = self.run_samples([sample(0), sample(1999), sample(2100)], [0, 2, 2.1])
        self.assertEqual(rows[-1]["elapsed_s"], 2.1)
        self.assertEqual(rows[-1]["samples"], 3)

    def test_stops_on_bad_timer_or_loss_of_continuity(self):
        for event, when in ((sample(0), 2), (sample(2000, remaining_ms=1000), 2),
                            (sample(2000, since_activity_ms=1), 2), (sample(7000), 7),
                            (sample(9000), 2), (sample(2000, forward_id="1"), 2),
                            (sample(2000, state_write_failed=True), 2),
                            (sample(2000, pcf8574={"online": False}), 2),
                            (sample(2000, accelerated=True), 2)):
            with self.subTest(event=event), self.assertRaises(RuntimeError):
                self.run_samples([sample(0), event], [0, when])


if __name__ == "__main__":
    unittest.main()
