# Kiroku - Roadmap

Backlog of features **beyond M3** (see [milestones.md](milestones.md)). This is a list of ideas, not a
commitment and not ordered by priority. Anything that would need a new dependency must be an optional
target, OFF by default, and appear in [relations.md#requires](relations.md#requires) before it ships.

**Status (v0.1.0):** nothing on this list is implemented; every row is `not started`. A tee / fan-out can already be written today as a callback sink that forwards to several sinks.

| Idea | What it would add | Notes | Status |
|------|-------------------|-------|--------|
| File rotation and size/time policies | A file sink that rolls over by size or time and keeps N files | Needs file-system calls; keep it a separate sink so the core stays portable | not started |
| Async queue / worker-thread sink | Records are queued and written by a background thread | Needs threads and a bounded queue with a documented drop policy; opt-in only | not started |
| syslog / journald sink | Records go to the system log with the matching severity | Platform-specific optional target; severity names map from the six levels | not started |
| Sampling, rate limiting and dedupe | Drop or collapse repeated records ("repeated N times") | Per logger and per message key; counters must be bounded | not started |
| Hierarchical level config | Levels by logger name (`net=debug,db=warn`) and from the environment (`KIROKU_LEVEL`) | The core never reads the environment today; this would be an opt-in helper | not started |
| Structured error / stack capture | An error field that carries a code, a message and, where the platform allows, a stack | Bounded, borrowed strings; escaping applies as everywhere | not started |
| Trace / span id fields | Well-known fields for trace and span identifiers | Plain typed fields; no tracing system is required or implied | not started |
| Context propagation | A way to carry preset fields through call chains without passing a logger | Needs a decision on thread-local state vs explicit passing | not started |
| Binary / CBOR output | A compact binary formatter | Needs a reader; interacts with the log reader item below | not started |
| Log reader / tail helpers for a UI widget | Read the ring buffer or a file tail, filter by level, search | Helps a TUI log panel; a pure function over bytes, no terminal | not started |
| Tee / fan-out sink | One logger writing to several sinks | Small; can also be done today with a callback sink | not started |
| Windows Event Log sink | Records go to the Windows event log | Optional Windows-only target | not started |
