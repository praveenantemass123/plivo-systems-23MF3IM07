# NOTES.md

## Final Protocol Design

**Use this delay_ms for grading:** `200`

### Design Summary (≤ 10 sentences)

The sender implements **Forward Error Correction (FEC)** by appending the previous frame's 160-byte payload to each outgoing UDP packet, producing a 324-byte "FEC packet." To stay within the 2.0x bandwidth cap, every 10th packet is sent plain (164 bytes), keeping average overhead at 1.93x. The receiver uses a `seen[]` bitmask to deduplicate arrivals: when a 324-byte FEC packet arrives with seq=N, it immediately forwards payload N, then reconstructs and forwards payload N-1 from the tail — recovering any packet lost by the relay without a round-trip retransmission. FEC was chosen over ARQ (Negative Acknowledgement retransmission) because Profile A has up to 40ms one-way delay, making round-trip recovery too slow for tight playout deadlines. Both sender and receiver use 4 MB socket buffers (`SO_RCVBUF`/`SO_SNDBUF`) to absorb burst releases from the relay's delay heap without OS-level packet drops. The protocol handles duplicate packets (relay dup rate 0.5%) safely via the seen[] dedup bitmask. The design fails when two consecutive packets are both dropped by the relay (FEC can only recover N-1 if N arrives); Profile A's 2% loss rate makes back-to-back drops statistically rare (~0.04% probability per pair). The implementation is single-threaded in both sender and receiver, using blocking `recvfrom` loops, which is safe because the harness kills both processes at run end.

## Known Edge Cases

- **Consecutive drops:** If both packet N and N+1 are dropped, packet N cannot be recovered. At 2% loss, probability ≈ 0.04% per frame, statistically safe.
- **Every 10th packet has no FEC:** A drop of a "plain" packet (seq % 10 == 0) is not recoverable from the next packet. FEC coverage is 90%.
- **seq overflow:** The seen[] array is sized MAX_FRAMES=4096 (~82 seconds at 20ms/frame). Runs longer than ~82s would need a larger buffer or modular indexing.
