# Deo B: red i isporuka poruke

## Početak rada

Uz AI alat, pokreni ga u korenu repoa i pošalji:

> Radim Deo B projekta. Pročitaj AGENTS.md, zatim spec/overview.md, spec/protocol.md, spec/part-b.md i spec/testing.md, pa Common/Protocol.h i Broker/Broker.h. Kreni od koraka 1 iz spec/part-b.md. Menjaj samo fajlove Dela B. Posle svakog koraka pokreni navedene provere i pokaži mi rezultat pre commit-a.

Bez AI alata, pročitaj iste fajlove tim redom.

Provera okruženja: `PriorityMessageQueue.slnx` mora da se kompajlira odmah posle kloniranja, pre bilo kakve izmene.

## Fajlovi i commit-i

Grana `part-b`. Fajlovi već postoje sa svim potpisima; menja se sadržaj funkcija. `.vcxproj` i `.slnx` se ne diraju.

| Korak | Fajl | Commit | Provera |
|---|---|---|---|
| 1 | `Broker/PriorityQueue.cpp` | `Add priority queue` | Test reda, dole |
| 2 | `Broker/Delivery.cpp` | `Add message delivery` | Build |
| 3 | `Consumer/Consumer.cpp` | `Add consumer` | B1 do B4 iz `testing.md` |
| 4 | `Admin/Admin.cpp` | `Add admin` | B5 iz `testing.md` |

Korak 1 ne zavisi ni od čega. Pre koraka 2 preuzmi `main` (`git fetch`, `git merge origin/main`), da dobiješ server i Producer.

Funkcije koje poziva Deo A (`queueInit`, `queueDestroy`, `queuePush`, `handleReceive`, `handleAck`, `handleStatus`, `releasePending`) moraju zadržati potpis i ponašanje opisano ovde. Polja u `QueueNode`, `QueueList` i `PriorityQueue` koristi samo Deo B. Ako ti treba drugačije polje, dogovori izmenu `Broker.h`, jer je zajednički.

## Korak 1: `PriorityQueue.cpp`

Red čine tri dvostruko ulančane liste, `lists[PRIORITY_LOW]`, `lists[PRIORITY_MEDIUM]` i `lists[PRIORITY_HIGH]`. Svaka je sortirana po `sentAt` rastuće. Redosled isporuke je: cela HIGH lista, zatim MEDIUM, zatim LOW.

Poruka u redu je u jednom od dva stanja:

| Stanje | `inFlight` | Brojač | Značenje |
|---|---|---|---|
| spremna | `false` | `status.ready[p]` | Čeka da je neko preuzme |
| isporučena | `true` | `status.inFlight[p]` | Consumer je ima, ali je nije potvrdio |

### Funkcije

**`bool queueInit(PriorityQueue* queue)`**
Postavi sva polja na nulu, napravi `readySemaphore` (početno 0, maksimum `MAX_QUEUE_SIZE`) i inicijalizuj `lock`. Vraća `false` ako semafor nije napravljen.

**`void queueDestroy(PriorityQueue* queue)`**
Oslobodi sve čvorove iz sve tri liste, zatvori semafor i obriši kritičnu sekciju. Deo A je zove tek kad su sve niti završene.

**`uint32_t queuePush(PriorityQueue* queue, const Message* message)`**
- Ulaz: `priority` (već proveren, 0 do 2), `sentAt` i `text`. Polje `id` u ulazu se ignoriše.
- Zauzmi čvor, kopiraj poruku, dodeli `id = ++lastId`, ubaci je na sortirano mesto, uvećaj `ready[p]` i `size`. Posle izlaska iz kritične sekcije uvećaj semafor za 1.
- Mesto se traži od repa ka glavi, dok je `sentAt` prethodnika **veći** od novog. Poruke sa istim `sentAt` tako ostaju u redosledu dolaska.
- Vraća id. Vraća 0 ako je `size == MAX_QUEUE_SIZE` ili nema memorije; tada se red ne menja.

**`bool queueTake(PriorityQueue* queue, HANDLE stopEvent, Message* message)`**
- Čeka preko `WaitForMultipleObjects` na `{ stopEvent, readySemaphore }`, tim redom, bez vremenskog ograničenja. Ako se signalizira `stopEvent`, vraća `false`.
- Inače uđe u kritičnu sekciju, uzme prvu spremnu poruku iz najvišeg prioriteta koji je ima, postavi `inFlight = true`, prebaci je iz `ready[p]` u `inFlight[p]`, kopira je u `message` i vrati `true`.
- Poruka **ostaje u listi**.

**`bool queueAck(PriorityQueue* queue, uint32_t id)`**
Nađe poruku sa tim id-em koja je `inFlight`, izbaci je iz liste, umanji `inFlight[p]` i `size`, oslobodi čvor i vrati `true`. Vraća `false` ako takve poruke nema ili nije isporučena.

**`void queueRequeue(PriorityQueue* queue, uint32_t id)`**
Nađe poruku sa tim id-em koja je `inFlight`, vrati je u stanje spremna, prebaci brojač i uveća semafor za 1. Ne pomera je u listi. Ako poruke nema, ne radi ništa.

**`void queueGetStatus(PriorityQueue* queue, QueueStatus* status)`**
Kopira brojače unutar kritične sekcije, da Admin dobije usklađeno stanje.

### Pravila sinhronizacije

- `lock` štiti liste, `status`, `size` i `lastId`. Svako čitanje i svaka izmena idu unutar njega.
- `readySemaphore` broji spremne poruke koje još niko nije preuzeo. Uvećava se tačno jednom u `queuePush` i jednom u `queueRequeue`. Nigde drugde.
- Prvo se poruka upiše u listu, pa se uveća semafor. Zato nit koja prođe semafor sigurno nalazi spremnu poruku.
- Na semafor se čeka **pre** ulaska u kritičnu sekciju. Obrnuto bi zaključalo red: nit bi čekala poruku, a niko ne bi mogao da je ubaci.
- Svaki `EnterCriticalSection` ima `LeaveCriticalSection` na svakom izlazu iz funkcije, i kod greške.
- `malloc` i `free` mogu van kritične sekcije, pa je ona kraća.

### Test reda

Sačuvaj kod ispod kao `scratch\queue_test.cpp` (folder `scratch` git ignoriše). U Developer PowerShell for VS 2026, iz korena repoa:

```
cl /nologo /W4 /sdl /std:c++17 /MDd /Zi scratch\queue_test.cpp Broker\PriorityQueue.cpp /Fo:scratch\ /Fd:scratch\ /Fe:scratch\queue_test.exe
scratch\queue_test.exe
```

Poslednja linija mora biti `ALL PASSED (0 failed)`. Pokreni ga bar 10 puta, jer se greške u sinhronizaciji ne javljaju svaki put. Sa početnim praznim funkcijama test se kompajlira, ali pada; to je očekivano.

```cpp
#include "../Broker/Broker.h"

const int THREADS = 4;
const int PER_THREAD = 5000;
const int TOTAL = THREADS * PER_THREAD;

static PriorityQueue queue;
static HANDLE stopEvent;
static LONG seen[TOTAL + 1];
static LONG taken;
static int failures;

static void check(bool condition, const char* name) {
    printf("%s  %s\n", condition ? "PASS" : "FAIL", name);
    if (!condition) failures++;
}

static uint32_t push(uint8_t priority, uint64_t sentAt) {
    Message message = {};
    message.priority = priority;
    message.sentAt = sentAt;
    strcpy_s(message.text, "test");
    return queuePush(&queue, &message);
}

static bool statusIs(uint32_t ready, uint32_t inFlight) {
    QueueStatus status = {};
    queueGetStatus(&queue, &status);
    uint32_t readySum = 0;
    uint32_t inFlightSum = 0;
    for (int i = 0; i < PRIORITY_COUNT; i++) {
        readySum += status.ready[i];
        inFlightSum += status.inFlight[i];
    }
    return readySum == ready && inFlightSum == inFlight;
}

static void testOrder() {
    push(PRIORITY_LOW, 50);
    push(PRIORITY_MEDIUM, 40);
    push(PRIORITY_HIGH, 30);
    push(PRIORITY_LOW, 20);
    push(PRIORITY_HIGH, 10);
    push(PRIORITY_HIGH, 20);
    check(statusIs(6, 0), "six messages are ready");

    const uint8_t priorities[] = { PRIORITY_HIGH, PRIORITY_HIGH, PRIORITY_HIGH, PRIORITY_MEDIUM, PRIORITY_LOW, PRIORITY_LOW };
    const uint64_t times[] = { 10, 20, 30, 40, 20, 50 };
    bool ordered = true;
    for (int i = 0; i < 6; i++) {
        Message message = {};
        if (!queueTake(&queue, stopEvent, &message) || message.priority != priorities[i] || message.sentAt != times[i]) {
            ordered = false;
            break;
        }
        queueAck(&queue, message.id);
    }
    check(ordered, "order is priority first, then send time");
    check(statusIs(0, 0), "queue is empty after every ACK");
}

static void testAckAndRequeue() {
    uint32_t first = push(PRIORITY_MEDIUM, 1);
    uint32_t second = push(PRIORITY_MEDIUM, 2);
    Message message = {};

    bool ok = queueTake(&queue, stopEvent, &message) && message.id == first;
    check(ok, "oldest message is taken first");
    check(statusIs(1, 1), "taken message stays in the queue until ACK");
    check(!queueAck(&queue, 999999), "ACK with an unknown id is refused");
    check(!queueAck(&queue, second), "ACK for a message that was not taken is refused");

    queueRequeue(&queue, first);
    check(statusIs(2, 0), "requeued message is ready again");
    ok = queueTake(&queue, stopEvent, &message) && message.id == first;
    check(ok, "requeued message keeps its place");
    check(queueAck(&queue, first), "ACK removes the message");
    check(!queueAck(&queue, first), "second ACK for the same id is refused");
    ok = queueTake(&queue, stopEvent, &message) && message.id == second && queueAck(&queue, second);
    check(ok, "next message follows");
    check(statusIs(0, 0), "queue is empty");
}

static DWORD WINAPI producerThread(LPVOID param) {
    int offset = *(int*)param;
    for (int i = 0; i < PER_THREAD; i++) push((uint8_t)((i + offset) % PRIORITY_COUNT), i);
    return 0;
}

static DWORD WINAPI consumerThread(LPVOID) {
    Message message = {};
    for (int i = 1; queueTake(&queue, stopEvent, &message); i++) {
        if (i % 10 == 0) {
            queueRequeue(&queue, message.id);
            continue;
        }
        queueAck(&queue, message.id);
        if (message.id <= (uint32_t)TOTAL) InterlockedIncrement(&seen[message.id]);
        if (InterlockedIncrement(&taken) == TOTAL) SetEvent(stopEvent);
    }
    return 0;
}

static void testConcurrency() {
    HANDLE threads[THREADS * 2];
    int offsets[THREADS];
    for (int i = 0; i < THREADS; i++) {
        offsets[i] = i;
        threads[i] = CreateThread(NULL, 0, consumerThread, NULL, 0, NULL);
        threads[THREADS + i] = CreateThread(NULL, 0, producerThread, &offsets[i], 0, NULL);
    }
    DWORD result = WaitForMultipleObjects(THREADS * 2, threads, TRUE, 30000);
    check(result != WAIT_TIMEOUT, "all threads finish");
    if (result == WAIT_TIMEOUT) return;
    for (int i = 0; i < THREADS * 2; i++) CloseHandle(threads[i]);

    bool exactlyOnce = true;
    for (int i = 1; i <= TOTAL; i++) {
        if (seen[i] != 1) exactlyOnce = false;
    }
    check(exactlyOnce, "every message is delivered exactly once");
    check(statusIs(0, 0), "queue is empty after the stress test");
}

static DWORD WINAPI blockedThread(LPVOID param) {
    Message message = {};
    *(bool*)param = queueTake(&queue, stopEvent, &message);
    return 0;
}

static void testStop() {
    bool result = true;
    HANDLE thread = CreateThread(NULL, 0, blockedThread, &result, 0, NULL);
    if (thread == NULL) return;
    check(WaitForSingleObject(thread, 300) == WAIT_TIMEOUT, "take waits on an empty queue");
    SetEvent(stopEvent);
    check(WaitForSingleObject(thread, 3000) == WAIT_OBJECT_0 && !result, "stop event wakes the waiting thread");
    CloseHandle(thread);
}

static void runTest(void (*test)()) {
    stopEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    check(queueInit(&queue), "queue is initialized");
    test();
    queueDestroy(&queue);
    CloseHandle(stopEvent);
}

int main() {
    runTest(testOrder);
    runTest(testAckAndRequeue);
    runTest(testConcurrency);
    runTest(testStop);
    printf("\n%s (%d failed)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures;
}
```

## Korak 2: `Delivery.cpp`

Ove funkcije zove nit klijenta iz `Broker.cpp`. `false` znači "zatvori vezu". `ClientSession` pripada jednoj niti, pa `pendingId` ne treba bravu. `pendingId == 0` znači da Consumer ne drži nijednu poruku.

**`bool handleReceive(ClientSession* session)`**
1. Ako je `pendingId != 0`, vrati `sendRejection(..., "Previous message is not acknowledged")`.
2. Pozovi `queueTake`. Ako vrati `false`, Broker se gasi: vrati `false`.
3. Upiši `pendingId = message.id`, **pa tek onda** pošalji `PACKET_MESSAGE`. Ako slanje ne uspe, `releasePending` tako zna koju poruku treba vratiti.
4. Vrati rezultat slanja.

**`bool handleAck(ClientSession* session, const Packet* packet)`**
1. Id je u `packet->body.ack.id`. Ako je `pendingId == 0`, ako se id-evi razlikuju ili ako `queueAck` vrati `false`, vrati `sendRejection(..., "Message id does not match the pending message")`.
2. Postavi `pendingId = 0` i pošalji `PACKET_ACK_OK`.

**`bool handleStatus(ClientSession* session)`**
`queueGetStatus`, pa pošalji `PACKET_STATUS`.

**`void releasePending(ClientSession* session)`**
Ako je `pendingId != 0`, pozovi `queueRequeue` i postavi `pendingId = 0`. Deo A je zove jednom, kad se nit klijenta završava.

Ispis u konzoli Brokera, van kritične sekcije:

```
Delivered #12 [HIGH]
Acknowledged #12
Requeued #12
```

## Korak 3: `Consumer.cpp`

Kostur je isti kao u `Producer.cpp`: `WSAStartup`, `connectToBroker` sa adresom iz prvog argumenta ili `DEFAULT_ADDRESS`, petlja sa menijem, `closesocket`, `WSACleanup`.

```
Connected to broker at 127.0.0.1

1. Receive message
2. Acknowledge message
3. Auto receive N messages
0. Exit
> 1
Waiting for a message...
#1 [HIGH] pump failure
> 2
Acknowledged #1
> 3
Count: 3
#4 [HIGH] random message 7
#2 [MEDIUM] random message 1
#3 [LOW] random message 2
Received 3 messages in 2 ms
```

- Program pamti id poslednje nepotvrđene poruke. Opcija 2 bez preuzete poruke ispiše `Nothing to acknowledge.`
- Opcija 3 za svaku poruku šalje `RECEIVE`, ispiše je i šalje `ACK`. Ako dobije `REJECTED`, ispiše razlog i prekine petlju.
- Svaka poruka se ispisuje kao `#<id> [<PRIORITET>] <tekst>`, sama u liniji. Skripta za stress test u `testing.md` čita taj format.
- Izlaz bez potvrde je dozvoljen: Broker tada vraća poruku u red. Tako se na odbrani pokazuje da se poruka ne gubi.
- Prekid veze: `Connection to broker lost.` i kraj programa.

## Korak 4: `Admin.cpp`

```
Connected to broker at 127.0.0.1

1. Queue status
0. Exit
> 1
Priority     Ready  In flight  Total
HIGH             2          1      3
MEDIUM           0          0      0
LOW              5          0      5
Total            7          1      8
```

Redovi idu od HIGH ka LOW. `Total` je zbir spremnih i isporučenih, jer su i isporučene poruke još u redu.

## Gotovo je kad

- [ ] Build prolazi bez upozorenja, Debug i Release.
- [ ] Test reda prolazi 10 puta zaredom.
- [ ] Prolaze scenariji B1 do B5 iz `testing.md`.
- [ ] `git diff main --stat` pokazuje samo četiri fajla Dela B.
- [ ] U kodu nema komentara, a svi ispisi su na engleskom.

## Obrasci sa vežbi

| Obrazac | Gde je na vežbama | Gde se koristi |
|---|---|---|
| Ulančana lista sa `head` i `tail`, prevezivanje | Vežbe 1, slajdovi 15 i 17 | Ubacivanje i brisanje čvora |
| `malloc` i `free` tačno jednom | Vežbe 1, slajd 9 | `queuePush`, `queueAck`, `queueDestroy` |
| Kritična sekcija | Vežbe 2, slajd 11 | `lock` |
| Semafor kao brojač | Vežbe 2, slajd 13 | `readySemaphore` |
| Proizvođač i potrošač | Vežbe 2, slajd 14 | `queuePush` i `queueTake` |
| Buđenje niti pri gašenju | Vežbe 2, slajd 17 | `stopEvent` |
| Granice poruka, `recvAll` | Vežbe 3, slajd 19 | `recvPacket` |

## Pitanja za odbranu

**Gde se poruke sortiraju?** Pri ubacivanju. Prioritet bira listu, a poruka se u njoj ubacuje na mesto po vremenu slanja. Red je zato uvek sortiran i nema potrebe za ponovnim sortiranjem svih poruka.

**Kolika je složenost?** Ubacivanje je tipično O(1), jer nova poruka obično ima najveće vreme i ide na rep. Najgori slučaj je O(n), kad poruke stižu mnogo izmešano.

**Zašto i semafor i kritična sekcija?** Semafor broji poruke i pušta niti kad ima posla. Kritična sekcija štiti pokazivače u listi. Jedno ne može da zameni drugo.

**Zašto nema drugog semafora, za slobodna mesta?** Na vežbama proizvođač čeka kad je bafer pun. Ovde Broker umesto čekanja odmah odbija poruku sa razlogom, pa Producer ne ostaje blokiran.

**Kako se garantuje da se poruka ne izgubi?** Preuzimanje je samo označi. Briše se tek posle `ACK`. Ako se veza prekine ranije, ponovo postaje spremna.

**Može li ista poruka stići dva puta?** Da, ako Consumer obradi poruku i pukne pre slanja `ACK`. Isporuka je "bar jednom". Dva Consumer-a nikad ne drže istu poruku istovremeno.

**Da li HIGH poruke mogu zauvek da zadrže LOW?** Da, ako HIGH stalno pristižu. To je posledica zadatka, koji traži da se HIGH uvek obradi prvi.

**Zašto Admin vidi i isporučene poruke?** One su još u redu dok ih Consumer ne potvrdi.
