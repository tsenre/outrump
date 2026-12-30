// SPDX-License-Identifier: GPL-3.0-or-later
#include "altavoz.h"
#include <windows.h>
#include <mmsystem.h>
#include <cmath>
static const int FR = 48000, N = 480, NB = 4, ANILLO = 1 << 14, META = 1500;   // 4 blocks of 10 ms and about 31 ms queued
static HWAVEOUT wo; static HANDLE ev, hilo; static WAVEHDR hd[NB]; static int16_t bf[NB][N * 2], an[ANILLO][2]; static volatile LONG esc = 0, lec = 0, vivo = 0; static bool cebado = false, callado = false; static Altavoz* yo;
static void llena(int16_t* d) {
    int hay = esc - lec; if (!cebado && hay >= META) cebado = true;
    static int16_t ul[2]; for (int i = 0; i < N; i++) { if (cebado && lec != esc) { ul[0] = an[lec & (ANILLO - 1)][0]; ul[1] = an[lec & (ANILLO - 1)][1]; InterlockedIncrement(&lec); } else { if (cebado) { yo->cortes++; cebado = false; } ul[0] = ul[0] * 63 / 64; ul[1] = ul[1] * 63 / 64; }
        d[i * 2] = ul[0]; d[i * 2 + 1] = ul[1]; }
    if (yo->copia) yo->copia->insert(yo->copia->end(), d, d + N * 2); if (callado) for (int i = 0; i < N * 2; i++) d[i] = 0;
}
static DWORD WINAPI bucle(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    while (vivo) { WaitForSingleObject(ev, 50); for (int i = 0; i < NB; i++) if (hd[i].dwFlags & WHDR_DONE) { hd[i].dwFlags &= ~WHDR_DONE; llena(bf[i]); waveOutWrite(wo, &hd[i], sizeof hd[i]); } } return 0;
}
bool Altavoz::abre(bool mudo) {
    yo = this; callado = mudo; WAVEFORMATEX w{}; w.wFormatTag = WAVE_FORMAT_PCM; w.nChannels = 2; w.nSamplesPerSec = FR; w.wBitsPerSample = 16; w.nBlockAlign = 4; w.nAvgBytesPerSec = FR * 4;
    ev = CreateEvent(0, FALSE, FALSE, 0); if (waveOutOpen(&wo, WAVE_MAPPER, &w, (DWORD_PTR)ev, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) { wo = 0; return false; }
    for (int i = 0; i < NB; i++) { hd[i].lpData = (LPSTR)bf[i]; hd[i].dwBufferLength = N * 4; waveOutPrepareHeader(wo, &hd[i], sizeof hd[i]); waveOutWrite(wo, &hd[i], sizeof hd[i]); }
    vivo = 1; hilo = CreateThread(0, 0, bucle, 0, 0, 0); return true;
}
void Altavoz::cierra() { if (!wo) return; vivo = 0; SetEvent(ev); WaitForSingleObject(hilo, 500); waveOutReset(wo); for (auto& h : hd) waveOutUnprepareHeader(wo, &h, sizeof h); waveOutClose(wo); wo = 0; }
void Altavoz::mete(const std::vector<int16_t>& s, double frec) {
    if (!wo) return; if (esc - lec > META * 4) return;                 // too much queued: skip this piece so it does not lag behind
    static double pos = 0; static float ant[2], fil[2]; cola = esc - lec; static double media = META; media += (cola - media) * .02;
    double aj = (media - META) / META * .004; aj = aj > .005 ? .005 : aj < -.005 ? -.005 : aj; double paso = frec / FR * (1 + aj);
    static const float K = 1 - std::exp(-2 * 3.14159265f * 17000 / 62500);                    // softens the edges of the samples
    for (size_t i = 0; i + 1 < s.size(); i += 2) { float n[2]; for (int c = 0; c < 2; c++) { fil[c] += (s[i + c] - fil[c]) * K; n[c] = fil[c]; }
        while (pos < 1) { if (esc - lec < ANILLO - 1) { for (int c = 0; c < 2; c++) { float v = (ant[c] + (n[c] - ant[c]) * (float)pos) * volumen * 1.6f; an[esc & (ANILLO - 1)][c] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); } InterlockedIncrement(&esc); } pos += paso; }
        pos -= 1; ant[0] = n[0]; ant[1] = n[1]; }
}
