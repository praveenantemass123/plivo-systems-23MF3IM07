# Run Log

## Profile A — Tuning Runs

| # | delay_ms | miss % | overhead | result | what changed |
|---|----------|--------|----------|--------|--------------|
| 1 | 60 | 13.73% | 1.02x | ❌ INVALID | Baseline — no changes. Relay dropped 34 pkts, all lost permanently. |
| 2 | 60 | 12.13% | 2.02x | ❌ INVALID | Added FEC (prev payload in every packet). Overhead exceeded 2.0x cap. |
| 3 | 200 | 11.73% | 1.93x | ❌ INVALID | Reduced FEC to 90% of packets (skip every 10th). Overhead OK but miss rate high due to usleep stall in receiver. |
| 4 | 200 | 0.27% | 1.93x | ✅ VALID | Removed usleep. Added seen[] dedup bitmask. 4 misses only. **BASELINE.** |
