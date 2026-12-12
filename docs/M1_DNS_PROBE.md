# M1 DNS probe

Commit: `11fa666`

Deployed `build/app/PPSA99456/eboot.bin` to the console and launched `PPSA99456` once. The probe file is `/download0/movian-dns.txt` inside the title sandbox.

## eboot sizes

| copy | bytes |
| --- | ---: |
| `E:\ps5-tools\logs\eboot-m1.bin` (local copy of the built eboot) | 8372823 |
| `/data/homebrew/PPSA99456/eboot.bin` | 8372823 |
| `/system_ex/app/PPSA99456/eboot.bin` | 8372823 |

## shell cat

Command: `cat /mnt/sandbox/PPSA99456_000/download0/movian-dns.txt`

`exit_code` 0, `err` null. stdout:

```
[movian-dns] probe begin
[movian-dns] ready=1 pool=3001 resolver=14 ntoa=0
```
