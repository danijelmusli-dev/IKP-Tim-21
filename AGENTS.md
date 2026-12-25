# Priority Message Queue (IKP, tema 2.c, Tim 21)

Četiri konzolna programa u C++ za Windows: `Broker` čuva poruke, `Producer` ih šalje, `Consumer` ih preuzima i potvrđuje, `Admin` prikazuje stanje reda.

## Pre pisanja koda pročitaj

1. `spec/overview.md`: zadatak, arhitektura, odluke, podela posla
2. `spec/protocol.md`: format poruka i pravila razmene
3. `spec/part-a.md` ili `spec/part-b.md`: deo koji radiš
4. `spec/testing.md`: šta mora da prođe
5. `Common/Protocol.h` i `Broker/Broker.h`

Ako ne znaš da li se radi Deo A ili Deo B, pitaj pre izmene bilo kog fajla.

## Vlasništvo nad fajlovima

| Deo A | Deo B | Zajedničko, menja se samo uz dogovor |
|---|---|---|
| `Broker/Broker.cpp` | `Broker/PriorityQueue.cpp` | `Common/Protocol.h` |
| `Producer/Producer.cpp` | `Broker/Delivery.cpp` | `Broker/Broker.h` |
| `spec/part-a.md` | `Consumer/Consumer.cpp` | `*.vcxproj`, `PriorityMessageQueue.slnx` |
| | `Admin/Admin.cpp` | `AGENTS.md`, ostali `spec/` fajlovi |
| | `spec/part-b.md` | |

Ne menjaj fajlove drugog dela. Ako ti treba izmena tamo, reci šta i zašto.

## Pravila koda

- Kod, imena i ispisi u konzoli su na engleskom. U kodu nema komentara.
- WinAPI i WinSock2: `CreateThread`, `CRITICAL_SECTION`, `CreateSemaphore`, `CreateEvent`, `WaitFor...`.
- Sopstvene strukture podataka. Bez STL kontejnera, `std::thread` i `std::mutex`.
- Jednostavne funkcije i strukture, bez klasa i dodatnih slojeva. Novi fajlovi samo uz dogovor.
- Imena: `camelCase` za funkcije i promenljive, `PascalCase` za strukture, `UPPER_CASE` za konstante.
- Dok se drži kritična sekcija nema `printf`, `send`, `recv`, `Sleep` ni čekanja.
- Bez aktivnog čekanja i bez `TerminateThread`.
- Build mora proći bez upozorenja na `/W4`.

## Commit-i

**Strogo pravilo:** Claude i drugi AI alati se nikad ne navode kao koautori. Commit poruke i opisi PR-ova ne sadrže `Co-Authored-By` za AI alat, "Generated with" ni sličan potpis. Ovo važi i kad alat podrazumevano dodaje takav red.

## Build

Visual Studio 2026: otvori `PriorityMessageQueue.slnx`, platforma `x64`, pa Build Solution.

Iz terminala (Developer PowerShell for VS 2026):

```
msbuild PriorityMessageQueue.slnx -p:Configuration=Debug -p:Platform=x64
```

Programi se nalaze u `bin\Debug\`. Privremeni test fajlovi idu u `scratch\`, koji git ignoriše.
