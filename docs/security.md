# Kiroku - Security notes

A logger is a place where untrusted data (user input, network data, file names) is turned into text that
other people and tools read later. These notes describe the behavior of the library; the status below says
which part exists in v0.1.0.

**Status (v0.1.0, M0):** implemented and covered by unit tests, for the plain text formatter: escaping of
newlines, control bytes, ESC and ANSI sequences, NUL, invalid UTF-8 and C1 / bidi / line-separator code points in
the message, keys and values (`tests/escaping.c`, `tests/hostile_input.c`, exhaustive over every one- and two-byte
value); key restriction; the fixed record size with defined truncation (`tests/truncation.c`, guard bytes around
the buffer); the field and key limits; no heap allocation on the logging path; timestamp validation; no
printf-style API. Verified with AddressSanitizer and UndefinedBehaviorSanitizer and a fuzz smoke run
([development.md](development.md#verification-recipe)). **Not yet:** logfmt / JSON output and the JSON validity
guarantee (M1), redaction and the ring buffer (M2), thread-safety tests and fuzzing of the other formatters (M3).
The remaining rows below describe the planned behavior.

## Threats and mitigations

| Threat | Mitigation |
|--------|------------|
| **Log injection / forging**: a value containing `\n` or `\r` ends the record and starts a fake one | The formatters escape newlines, carriage returns and every other control character in keys, values and the message (`\n`, `\r`, `\t`, `\xNN`); one record is always exactly one line |
| **Terminal escape injection**: a value with an ANSI escape (`ESC [ ...`, OSC, etc.) changes what an operator sees when the log is shown with `cat` / `tail` or drawn by a widget | ESC (0x1B), C1 controls (0x80-0x9F as UTF-8) and DEL are escaped in every formatter; only the optional `kiroku_irodori` formatter emits escape sequences, and only its own styling, after the values were escaped |
| **Invalid UTF-8** breaks parsers or smuggles bytes | JSON output is always valid UTF-8 (bad bytes become `\ufffd`); text and logfmt show bad bytes as `\xNN` |
| **Key injection**: a field key such as `a=b c` or `"` changes the structure | Keys are restricted to a safe character set; other bytes are replaced; length is capped |
| **Format-string vulnerabilities** | There is no printf-style API that takes a caller-controlled format: the message is a plain string and data goes in typed fields |
| **Secrets in logs** (tokens, passwords, keys) | Fields can be marked sensitive (`kiroku_sensitive`); a redaction hook replaces their values before formatting, so they never reach any sink. Keys are matched by exact name, never by guessing values. Callers must still not put secrets into the **message** |
| **Unbounded output / denial of service** | A record never exceeds the buffer size (default 1024 bytes); overlong records are truncated and marked; preset fields, key length and the ring buffer are bounded; no heap use while logging |
| **Buffer overflows in formatting** | Every write checks the remaining space; lengths are `size_t` with overflow checks; fuzzing of the formatters is an M3 deliverable |
| **Log file permissions** | Kiroku writes to a `FILE*` / fd the caller opened. Recommended: create the file with owner-only permissions (`0600` on POSIX, a restrictive ACL on Windows), open with append mode, and do not log to world-writable directories. Whether Kiroku offers an "open file" helper that does this is an open item ([contract.md](contract.md#open-items)) |
| **Sensitive data in the ring buffer** | The ring buffer lives in caller memory and holds already-redacted, already-escaped records; it is not cleared on exit, so do not log secrets into it |
| **Race conditions** | A logger without a lock is not thread-safe; use the lock option when several threads share a logger or a sink. Locks never nest inside Kiroku, so it cannot deadlock itself |
| **Timestamps** | Records use the injected clock; a hostile or broken clock can only produce wrong times, never memory errors (the formatter validates the fields) |

## Guidance for callers

- Put variable data in fields, not in the message.
- Treat every value as hostile; do not pre-format values into the message.
- Do not rely on log text for access decisions or audit trails without a separate integrity mechanism.
- Log to a file with restrictive permissions, never to stdout/stderr of a full-screen TUI.
- Mark credentials, tokens and keys sensitive; prefer not to log them at all.
