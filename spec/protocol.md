# Protokol

Kod je u `Common/Protocol.h`. Ovaj dokument opisuje šta ide kroz mrežu i kako se funkcije koriste.

## Okvir

```
[type 1B][length 4B][body length B]
```

- `length` je dužina tela, bez zaglavlja.
- Višebajtni brojevi idu u mrežnom redosledu (Big Endian).
- Strukture su pakovane sa `#pragma pack(1)`, bez dopune.
- Dužina tela je fiksna za svaki tip. Paket sa drugačijom dužinom ili nepoznatim tipom je neispravan i veza se zatvara.

## Tipovi

| Broj | Tip | Smer | Telo | Bajtova |
|---|---|---|---|---|
| 1 | `PACKET_SEND` | Producer → Broker | `SendRequest` | 280 |
| 2 | `PACKET_ACCEPTED` | Broker → Producer | `SendResult` | 5 |
| 3 | `PACKET_REJECTED` | Broker → bilo ko | `Rejection` | 128 |
| 4 | `PACKET_RECEIVE` | Consumer → Broker | prazno | 0 |
| 5 | `PACKET_MESSAGE` | Broker → Consumer | `Message` | 269 |
| 6 | `PACKET_ACK` | Consumer → Broker | `AckRequest` | 4 |
| 7 | `PACKET_ACK_OK` | Broker → Consumer | prazno | 0 |
| 8 | `PACKET_QUEUE_STATUS` | Admin → Broker | prazno | 0 |
| 9 | `PACKET_STATUS` | Broker → Admin | `QueueStatus` | 24 |

## Tela, po bajtovima

| Struktura | Raspored (početni bajt: polje) |
|---|---|
| `SendRequest` | 0: `sentAt` 8B, 8: `priority` 16B, 24: `text` 256B |
| `SendResult` | 0: `id` 4B, 4: `priority` 1B |
| `Rejection` | 0: `reason` 128B |
| `Message` | 0: `id` 4B, 4: `priority` 1B, 5: `sentAt` 8B, 13: `text` 256B |
| `AckRequest` | 0: `id` 4B |
| `QueueStatus` | 0: `ready[3]` 12B, 12: `inFlight[3]` 12B |

- Prioritet kao broj: `0 = LOW`, `1 = MEDIUM`, `2 = HIGH`. Isti broj je indeks u `ready` i `inFlight`.
- `SendRequest.priority` je **tekst** koji je korisnik uneo. Prazan tekst znači da prioritet nije zadat.
- `sentAt` je UTC vreme iz `GetSystemTimePreciseAsFileTime`, u jedinicama od 100 ns.
- `id` dodeljuje Broker, počev od 1. Vrednost 0 znači "nema poruke".
- Tekstovi se uvek završavaju nulom.

## Razmena

Klijent pošalje zahtev i čeka odgovor. Svaki zahtev dobija tačno jedan odgovor. Jedna veza može da pošalje više zahteva, jedan za drugim.

```
SEND          →  ACCEPTED        poruka je u redu
              →  REJECTED        nevalidan prioritet, prazan tekst ili pun red

RECEIVE       →  MESSAGE         prva spremna poruka; ako je nema, odgovor stiže kad se pojavi
              →  REJECTED        prethodna poruka nije potvrđena

ACK           →  ACK_OK          poruka je obrisana
              →  REJECTED        id nije id poruke koju ovaj Consumer drži

QUEUE_STATUS  →  STATUS          uvek
```

Primer, jedan Producer i jedan Consumer:

```
Producer                     Broker                      Consumer
SEND "alarm" "HIGH"  ─────►
                     ◄─────  ACCEPTED id=1 HIGH
                                          ◄───────────   RECEIVE
                             MESSAGE id=1 ───────────►
                                          ◄───────────   ACK id=1
                             ACK_OK       ───────────►
```

## Razlozi odbijanja

| Tekst | Kada | Deo |
|---|---|---|
| `Invalid priority 'URGENT'. Allowed: LOW, MEDIUM, HIGH` | Prioritet nije prazan i nije nijedan od tri | A |
| `Message text is empty` | Prazan tekst poruke | A |
| `Queue is full` | `queuePush` je vratio 0 | A |
| `Previous message is not acknowledged` | `RECEIVE` dok Consumer drži nepotvrđenu poruku | B |
| `Message id does not match the pending message` | `ACK` sa pogrešnim id-em ili bez preuzete poruke | B |

Posle odbijanja veza ostaje otvorena.

## Prekid veze

- Bilo koja greška pri slanju ili prijemu znači da je veza gotova: Broker zatvara taj soket, a ostali klijenti rade dalje.
- Kad se Broker gasi, klijentu `recvPacket` vraća `false`. Klijent ispiše `Connection to broker lost.` i završi se.

## Funkcije iz `Protocol.h`

| Funkcija | Šta radi | Vraća |
|---|---|---|
| `sendPacket(socket, type, body)` | Šalje ceo paket. `body` je pokazivač na strukturu tog tipa, ili `NULL` kad je telo prazno | `false` ako je veza prekinuta |
| `recvPacket(socket, packet)` | Prima tačno jedan paket i proverava ga | `false` ako je veza prekinuta ili je paket neispravan |
| `sendRejection(socket, reason)` | Šalje `REJECTED` sa razlogom | Isto kao `sendPacket` |
| `connectToBroker(address)` | Povezuje klijenta na port 20000 | `INVALID_SOCKET` ako ne uspe |
| `priorityName(priority)` | Broj u tekst: `LOW`, `MEDIUM`, `HIGH` | Tekst |
| `readLine(prompt, buffer, size)` | Ispiše poruku i pročita jednu liniju, bez znaka za novi red | `false` na kraju ulaza |

**Redosled bajtova rešavaju `sendPacket` i `recvPacket`.** Ostatak koda nikad ne zove `htonl` ni `ntohl`; radi sa običnim brojevima.

Primer upotrebe u klijentu:

```cpp
Packet packet;
AckRequest request = { id };
if (!sendPacket(broker, PACKET_ACK, &request) || !recvPacket(broker, &packet)) {
    printf("Connection to broker lost.\n");
}
else if (packet.header.type == PACKET_REJECTED) {
    printf("Rejected: %s\n", packet.body.rejected.reason);
}
```
