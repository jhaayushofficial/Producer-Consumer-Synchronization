#include <windows.h>
#include <iostream>
#include <vector>
using namespace std;

int N = 10;
const int bufferSize = 3;
int buffer[bufferSize];
int topIdx = 0; // LIFO like your original
int pc = 0, cc = 0;
int NUM_PROD = 3;
int NUM_CONS = 5;

CRITICAL_SECTION cs;
HANDLE semEmpty; // counts free slots
HANDLE semFull;  // counts filled slots

DWORD WINAPI ProducerThread(LPVOID) {
    for (;;) {
        // Stop if we've already scheduled N items
        EnterCriticalSection(&cs);
        bool done = (pc >= N);
        LeaveCriticalSection(&cs);
        if (done) break;

        // Wait for an empty slot
        WaitForSingleObject(semEmpty, INFINITE);

        // Double-check budget after getting a slot
        EnterCriticalSection(&cs);
        if (pc >= N) {
            // Return the slot and exit
            LeaveCriticalSection(&cs);
            ReleaseSemaphore(semEmpty, 1, nullptr);
            break;
        }

        buffer[topIdx] = pc + 1;
        ++topIdx;
        ++pc;

        // Wake a consumer
        ReleaseSemaphore(semFull, 1, nullptr);
        LeaveCriticalSection(&cs);
    }
    return 0;
}

DWORD WINAPI ConsumerThread(LPVOID) {
    for (;;) {
        // Wait for an available item (or termination tokens later)
        WaitForSingleObject(semFull, INFINITE);

        EnterCriticalSection(&cs);

        // If we've already consumed N, exit without touching buffer
        if (cc >= N) {
            LeaveCriticalSection(&cs);
            break;
        }

        // Consume one item
        --topIdx;
        int val = buffer[topIdx];
        ++cc;

        // Print while holding the lock to preserve order
        cout << val << endl;

        // Free a slot
        ReleaseSemaphore(semEmpty, 1, nullptr);
        LeaveCriticalSection(&cs);
    }
    return 0;
}

int main() {
    InitializeCriticalSection(&cs);
    semEmpty = CreateSemaphore(nullptr, bufferSize, bufferSize, nullptr);
    semFull  = CreateSemaphore(nullptr, 0,          bufferSize, nullptr);

    vector<HANDLE> prodHandles, consHandles;
    prodHandles.reserve(NUM_PROD);
    consHandles.reserve(NUM_CONS);

    for (int i = 0; i < NUM_PROD; ++i)
        prodHandles.push_back(CreateThread(nullptr, 0, ProducerThread, nullptr, 0, nullptr));
    for (int i = 0; i < NUM_CONS; ++i)
        consHandles.push_back(CreateThread(nullptr, 0, ConsumerThread, nullptr, 0, nullptr));

    // Wait for producers to finish
    if (!prodHandles.empty())
        WaitForMultipleObjects((DWORD)prodHandles.size(), prodHandles.data(), TRUE, INFINITE);

    // Post termination tokens to wake any waiting consumers
    if (!consHandles.empty())
        ReleaseSemaphore(semFull, (LONG)consHandles.size(), nullptr);

    // Wait for consumers to finish
    if (!consHandles.empty())
        WaitForMultipleObjects((DWORD)consHandles.size(), consHandles.data(), TRUE, INFINITE);

    for (HANDLE h : prodHandles) CloseHandle(h);
    for (HANDLE h : consHandles) CloseHandle(h);
    CloseHandle(semEmpty);
    CloseHandle(semFull);
    DeleteCriticalSection(&cs);
    return 0;
}