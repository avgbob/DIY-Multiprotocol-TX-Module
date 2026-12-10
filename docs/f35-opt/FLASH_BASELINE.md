# AIR flash baselines

Upstream 1056d13dadc679ee78ec46277ea32851b49d64fb; clean fc2e2c9db11d9bf6c745455d4f355633fcf9a7af. The four-byte standard AETR headroom and 1024-byte worst overflow reproduce the historical measurements. Flash budget 120808 bytes.

| Target | Order | Upstream flash | Clean flash | Increment | Upstream RAM | Clean RAM |
|---|---|---:|---:|---:|---:|---:|
| standard | AETR | 119776 | 120804 | 1028 | 4696 | 4704 |
| standard | TAER | 119776 | 120820 | 1044 | 4696 | 4704 |
| standard | RETA | 119776 | 120804 | 1028 | 4696 | 4704 |
| five | AETR | 119776 | 120804 | 1028 | 4648 | 4664 |
| five | TAER | 119776 | 120820 | 1044 | 4648 | 4664 |
| five | RETA | 119776 | 120804 | 1028 | 4648 | 4664 |
| t18 | AETR | 120724 | 121752 | 1028 | 4648 | 4656 |
| t18 | TAER | 120724 | 121768 | 1044 | 4648 | 4656 |
| t18 | RETA | 120724 | 121752 | 1028 | 4648 | 4656 |
| tlite | AETR | 120788 | 121816 | 1028 | 4648 | 4656 |
| tlite | TAER | 120788 | 121832 | 1044 | 4648 | 4656 |
| tlite | RETA | 120788 | 121816 | 1028 | 4648 | 4656 |
