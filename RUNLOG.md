# Run Log

### Run 1 (Baseline Profile A)
* Delay Setting: 200ms
* Miss Rate: 9.60% (INVALID)
* Overhead: 1.93x
* Observation: Massive bufferbloat caused by WSL Python process stuttering. Packet bursts were queued in large OS buffers.

### Run 2 (Fast-Fail, No Buffers)
* Delay Setting: 200ms
* Miss Rate: ~9.53% (INVALID)
* Overhead: 2.00x
* Observation: Removing buffers caused the sender to drop burst packets instantly. Because they dropped in groups of 30+, FEC could not recover them, leading to an equivalent number of misses.

### Run 3 (100% FEC Coverage Attempt)
* Delay Setting: 200ms
* Miss Rate: 10.07% (INVALID)
* Overhead: 2.00x
* Observation: The 2% random relay drops were solved, but the burst drops/bufferbloat still caused >1% misses due to WSL scheduling stutters.

### Run 4 (Perfect Pacer 19ms)
* Delay Setting: 70ms
* Miss Rate: 0.13% (VALID)
* Overhead: 2.00x
* Observation: Re-implemented 4MB buffers on the sender to absorb WSL bursts. Paced the `sendto` calls exactly at 19ms apart (`usleep`). This completely prevented the Python relay from building a queue. The packets traversed the relay with zero queueing delay, successfully passing the tight 70ms deadline.

### Final Run (Submission Candidate)
* Configuration: `sender.c` with 19ms Pacer and %35 FEC. `receiver.c` with simple instant forward.
* Result: **VALID** score at **70ms** playout delay.
