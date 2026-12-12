# M1 DNS probe

Commit: `aaf1d38`

Deployed `build/app/PPSA99456/eboot.bin` to the console and launched `PPSA99456` once. The probe file is `/download0/movian-dns.txt` inside the title sandbox.

## eboot sizes

| copy | bytes |
| --- | ---: |
| `E:\ps5-tools\logs\eboot-m1.bin` (local copy of the built eboot) | 8373255 |
| `/data/homebrew/PPSA99456/eboot.bin` | 8373255 |
| `/system_ex/app/PPSA99456/eboot.bin` | 8373255 |

## shell cat

Command: `cat /mnt/sandbox/PPSA99456_000/download0/movian-dns.txt`

`exit_code` 0, `err` null. stdout:

```
[movian-dns] probe begin
[movian-dns] ready=1 pool=3001 resolver=14 ntoa=0
[movian-dns] addr=172.66.147.243
[movian-jail] enabled=0 dropped=0 acknowledged=0 data_open=0 status=0 path=disabled
```
