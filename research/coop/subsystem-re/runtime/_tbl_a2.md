| disp bucket | count |
|---|---|
| 0 (object first dword) | 358 |
| -4..-0x100 (member before this) | 903 |
| +4..+0x100 | 922 |
| +0x104..+0x1000 | 162 |
| other / >0x1000 | 34 |
| **total** | **2456** |

disp==0: 358 total, 309 plain object slot, 49 array element (`[reg+reg*4]`)