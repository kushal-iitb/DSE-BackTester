# pcap_backtester

C++17 backtester that replays DSE-TBT multicast market data captured to a pcap file.

## Pipeline

```
[ DSE-TBT ] --UDP 239.1.1.1:30001--> [ pcap_recorder ] --> file.pcap
                                                              |
                                                              v
                                                       [ pcap_backtester ] --> PnL report
```

Wire format matches `DSE::fo::OrderMessage` from `DSE-TBT/include/nse_fo_structs.hpp`
(38 bytes, packed, native endian).

## Build

```bash
cd pcap_backtester
cmake -S . -B build
cmake --build build -j
```

Produces `build/pcap_recorder` and `build/pcap_backtester`.

## Record

```bash
./build/pcap_recorder out.pcap                              # default 239.1.1.1:30001, until SIGINT
./build/pcap_recorder out.pcap 239.1.1.1 30001 0.0.0.0 60   # 60-second capture
```

No root needed. Output is a standard Ethernet-linktype pcap (Wireshark-compatible).

Alternative for live capture: `sudo tcpdump -i lo -w out.pcap udp port 30001`

## Backtest

```bash
./build/pcap_backtester out.pcap                  # auto-detect token, run sample strategy
./build/pcap_backtester out.pcap 12345 30001      # token=12345, port=30001
./build/pcap_backtester out.pcap 12345 30001 50 100   # take=0.50, stop=1.00 rupees
```

## Layout

```
include/
  nse_fo_structs.hpp   - wire structs (mirrors DSE-TBT)
  pcap_format.hpp      - pcap + Eth/IP/UDP headers
  pcap_writer.hpp      - synthesize frames -> pcap
  pcap_reader.hpp      - mmap pcap -> UDP payloads
  orderbook.hpp        - L3 book, N/M/C/T handlers
  strategy.hpp         - Strategy ABC
  backtester.hpp       - replay loop + fill matcher
src/
  *.cpp                - impls + recorder_main + backtest_main
strategies/
  simple_strategy.hpp  - EMA mean-reversion sample
```

## Notes / known gaps

- `OrderMessage` carries no buy/sell side field. The book stores orders order-by-order;
  L2 ladder population requires `Side` to be set externally. Best-bid/ask helpers exist
  but stay empty until side inference is wired in (currently `infer_side` returns Unknown).
- Fill matching is the simple "would have filled if a trade prints through my price" model,
  with zero queue position assumption.
- pcap reading is mmap-based (zero-copy). pcap writing uses buffered stdio.
- No latency simulation between strategy decision and order arrival. Add a delay
  in `Backtester::submit` if you need that.
