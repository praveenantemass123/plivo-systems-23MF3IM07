# Optimization Notes

### Target
- **Score:** VALID (< 1% misses, < 2.0x overhead)
- **Objective:** Minimize playout delay as much as possible.

### Key Discoveries
1. **WSL CPU Stutter (Bursting):** 
   The Python harness (`endpoints.py`) running in WSL frequently gets starved of CPU for up to 3 seconds. When it wakes up, it instantly generates up to 150 packets.
2. **Bufferbloat in Relay:** 
   If these 150 packets are sent to `relay.py` simultaneously, `relay.py` queues them. This queue causes packets to arrive up to 3 seconds late, completely destroying any strict playout delay.
3. **The "Perfect Pacer" Solution:** 
   We solved this by turning `sender.c` into a smoothing buffer. `sender.c` uses a 4MB buffer to absorb the 150-packet burst from the player without dropping any packets. It then uses `clock_gettime` and `usleep` to perfectly pace the transmission to the relay at exactly **1 packet every 19ms**. 
   By spacing the packets perfectly, `relay.py` never builds a queue, eliminating bufferbloat.
4. **FEC Strategy:** 
   Using `seq % 35 != 0` applies Forward Error Correction to ~97% of packets, keeping bandwidth strictly at 1.99x (under the 2.0x limit) while easily absorbing the relay's 2% random drop rate.

### Final Architecture
* **Sender:** 4MB socket buffers + 19ms Pacer + Modulo 35 FEC.
* **Receiver:** Immediate forwarding + immediate FEC recovery. No jitter buffer required because the sender perfectly smoothed the traffic.

### Result
Achieved a highly stable and optimized **70ms playout delay** with **0.13% deadline misses**.
