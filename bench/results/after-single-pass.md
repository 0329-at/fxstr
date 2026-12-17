# fxstr bench: after-single-pass

- date: 2026-12-17T20:14:51
- compiler: g++ (gcc) - g++ (x86_64-posix-seh-rev1, Built by MinGW-Builds project) 16.2.0
- platform: Windows-10-10.0.19045-SP0
- runs: 3 (minimum reported)

| probe | compile ms | expanded lines | peak constexpr ops | .text bytes | object bytes | gcc alloc KB |
| --- | --- | --- | --- | --- | --- | --- |
| p0_header_only | 1054 | 74929 | n/a | n/a | n/a | 113664 |
| p1_plus_chain_16 | 1089 | 74946 | n/a | n/a | n/a | n/a |
| p1_plus_chain_64 | 1210 | 74946 | n/a | n/a | n/a | n/a |
| p1_plus_chain_256 | 1973 | 74946 | 10231 | n/a | n/a | 174080 |
| p3_substr_chain_48 | 1133 | 74949 | 8562 | n/a | n/a | 121856 |
| p5_empty | 42 | 7 | n/a | n/a | n/a | n/a |
| p4_codegen | n/a | n/a | n/a | 632 | 2304 | n/a |
