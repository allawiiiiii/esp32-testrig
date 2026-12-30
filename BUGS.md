# Bugs found by the test rig

All four were found on 30 December 2026 by running `test_rig.py` against a real
ESP32 with a simulated car. Each test stays in the suite so the bug cannot come back.

| # | What the car did | What the board showed | Expected | Test |
|---|---|---|---|---|
| 1 | Sent half an answer, `41 0C 1F` | 1984 rpm | `--` | `test_bad_answer_shows_dashes` |
| 2 | Sent invalid characters, `41 0C ZZ ZZ` | 0 rpm | `--` | `test_bad_answer_shows_dashes` |
| 3 | Answered after 6 seconds, when the rpm had changed from 1111 to 2000 | 1111 rpm, an old value | never 1111 | `test_late_answer_is_ignored` |
| 4 | Needed 8 seconds before its first answer | Reconnected forever, no rpm | 1700 rpm | `test_slow_protocol_search` |

## 1. Half an answer became a believable number

The answer ends with two carriage returns. The length check counted them as data, so
the answer looked complete. The missing byte became 0: (31 * 256 + 0) / 4 = 1984.

This was the worst one. 1984 rpm looks normal, so nobody would notice it on the display.

**Fix:** all four characters must be hex digits, otherwise the board shows `--`.

## 2. Invalid characters became zero

`strtol` returns 0 for text that is not a number, so a broken answer looked like an
engine that was switched off.

**Fix:** the same hex check as above.

## 3. A late answer was read as the answer to the next question

The board gives up after 5 seconds and asks again. The first answer then arrived and was
taken as the answer to the second question.

**Fix:** close the connection on timeout and connect again, so an old answer has nowhere
to arrive.

## 4. The fix for bug 3 could stop the board from ever connecting

The first question makes a real adapter search for the car's protocol, which can take
several seconds. After the fix for bug 3, the board closed the connection after 5 seconds,
connected again and restarted the search, over and over.

**Fix:** the first question after connecting may take 15 seconds. The rest still get 5.
