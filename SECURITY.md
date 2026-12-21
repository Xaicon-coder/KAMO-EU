# Security

KAMO connects to an online lobby, exchanges data with other players' PCs, and updates itself. If
you find a way to abuse any of that, please report it **privately**, not in a public issue.
Examples: running code on another player's PC, taking over a room or someone's identity,
reading someone's `netplay_secret`, or getting a fake update installed.

**How to report:** use GitHub's private vulnerability reporting (Security tab > Report a
vulnerability). Include what you found, how to reproduce it, and which KAMO version you used.
The maintainer replies when they can; KAMO is a volunteer project. A fix ships in a release, and
the report is credited there unless you'd rather not be named.

Only the latest release is supported. Ordinary crashes and desyncs are not security issues:
open a normal bug report for those.

Never post your `netplay_secret` anywhere, not even in a bug report: it signs you in to the
lobby. If one leaked, delete the file, sign in with Discord again from KAMO, and tell the
maintainer privately as above.
