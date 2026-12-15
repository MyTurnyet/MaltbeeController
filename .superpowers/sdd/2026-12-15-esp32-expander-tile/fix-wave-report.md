# Fix wave report

Commits: [F] IODIRB brown-out detection, [t] N=8 feedback source test, [d] PCB doc/spec, [d] CLAUDE.md.

- A: PCB doc: GPA7/GPB7 warning at pin table plus open decision in section 6 (both mitigations); fault-recovery step rewritten; new 3.5 (RESET, A0-A2 defaults, 100 nF, BOOT/SETUP, status LEDs, input protection mirroring node board); spec dimness line now says green (PCB doc already said green).
- B: CLAUDE.md layout (four roots), FakeI2cPort, new classes in lists, cross-family nodeId note, GPA7 decision, flash 85.7%. Suite count corrected 65 -> 64 (the 65th `ls` entry is test_custom_runner.py).
- C: Mcp23017Bank reads back IODIRB after GPIOA each refresh; != 0x00 or read failure -> markFault -> reinit next run. Only IODIRB checked (IODIRA skipped to save an I2C read per chip). RED then GREEN. Existing refresh test adjusted from readCount+1 to +2 because each refresh now does two reads.
- D: N=8 feedback source poll test added.
- E: native 64/64 suites pass; esp32tile8 builds (Flash 85.7%, RAM 16.7%); esp32node4 builds (Flash 83.9%).

Concern: extra read raises per-refresh I2C time by roughly 1/3 per chip (8 chips ~ 5-8 ms before).
