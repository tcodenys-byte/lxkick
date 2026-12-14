/*
 * render_test.c - offline checks of the lxkick engine and sequencer
 *
 * Part of lxkick by byte. SPDX-License-Identifier: GPL-3.0-only
 *
 * Renders the init kick at several sample rates, writes WAV files and checks
 * level, length, pitch, rate independence, NaNs and the sequencer timing.
 */
#include "../engine/kick_engine.h"
#include "../engine/kick_seq.h"
#include "../engine/kick_presets.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, ...) do { if(!(cond)) { printf("FAIL: " __VA_ARGS__); printf("\n"); failures++; } else { printf("ok:   " __VA_ARGS__); printf("\n"); } } while(0)

static void writeWav(const char* path, const float* l, const float* r, int n, int sr)
{
	FILE* f = fopen(path, "wb"); if(!f) return;
	int dataBytes = n*2*2;
	fwrite("RIFF",1,4,f); int v = 36+dataBytes; fwrite(&v,4,1,f); fwrite("WAVEfmt ",1,8,f);
	v=16; fwrite(&v,4,1,f); short s=1; fwrite(&s,2,1,f); s=2; fwrite(&s,2,1,f);
	fwrite(&sr,4,1,f); v=sr*4; fwrite(&v,4,1,f); s=4; fwrite(&s,2,1,f); s=16; fwrite(&s,2,1,f);
	fwrite("data",1,4,f); fwrite(&dataBytes,4,1,f);
	for(int i=0;i<n;i++){ for(int c=0;c<2;c++){ float x=(c?r:l)[i]; if(x>1)x=1; if(x<-1)x=-1; short q=(short)lrintf(x*32767); fwrite(&q,2,1,f);} }
	fclose(f);
}

typedef struct { float peak; float lenMs; float f0; float f1; int nan; } Stats;

/* zero crossing frequency over a window of the left channel */
static float zcFreq(const float* x, int from, int to, int sr)
{
	int zc=0; int first=-1, last=-1;
	for(int i=from+1;i<to;i++) if((x[i-1] < 0 && x[i] >= 0)) { zc++; if(first<0) first=i; last=i; }
	if(zc < 2) return 0;
	return (zc-1) * (float)sr / (last-first);
}

static Stats analyse(const float* l, int n, int sr)
{
	Stats s = {0};
	int lastLoud = 0;
	for(int i=0;i<n;i++)
	{
		if(l[i] != l[i]) s.nan = 1;
		float a = fabsf(l[i]);
		if(a > s.peak) s.peak = a;
	}
	for(int i=0;i<n;i++) if(fabsf(l[i]) > s.peak*0.01f) lastLoud = i;
	s.lenMs = lastLoud*1000.f/sr;
	s.f0 = zcFreq(l, sr*2/1000, sr*12/1000, sr);   /* early: pitch sweep */
	s.f1 = zcFreq(l, sr*60/1000, sr*140/1000, sr); /* body */
	return s;
}

static int renderHit(int sr, const int* params, float** outL, float** outR, int seconds10)
{
	static LxKickEngine e;
	lxk_init(&e, (float)sr);
	if(params) for(int i=0;params[i]>=0;i+=2) lxk_setParam(&e, params[i], params[i+1]);
	int n = sr*seconds10/10;
	float* l = calloc(n,sizeof(float)); float* r = calloc(n,sizeof(float));
	lxk_render(&e, l, r, 100);   /* some silence first */
	lxk_trigger(&e, 127, 60, NULL, NULL);
	lxk_render(&e, l, r, n);
	*outL=l; *outR=r;
	return n;
}

/* ---- sequencer timing test ---- */
typedef struct { int count; int times[256]; int vel[256]; int cur; } TrigLog;
static void onTrig(void* user, uint8_t vel, uint8_t note, const LxkStep* st)
{
	(void)note; (void)st;
	TrigLog* t = (TrigLog*)user;
	if(t->count < 256) { t->times[t->count] = t->cur; t->vel[t->count] = vel; t->count++; }
}

int main(void)
{
	const int rates[] = { 44100, 48000, 88200, 96000, 192000 };
	Stats st[5];
	float* L[5]; float* R[5]; int N[5];
	for(int k=0;k<5;k++)
	{
		N[k] = renderHit(rates[k], NULL, &L[k], &R[k], 10);
		st[k] = analyse(L[k], N[k], rates[k]);
		char path[64]; snprintf(path,sizeof path,"init_kick_%d.wav",rates[k]);
		writeWav(path, L[k], R[k], N[k], rates[k]);
		printf("   %6d Hz: peak %.3f  length %.0f ms  early %.1f Hz  body %.1f Hz\n", rates[k], st[k].peak, st[k].lenMs, st[k].f0, st[k].f1);
		CHECK(!st[k].nan, "%d Hz: no NaN", rates[k]);
		CHECK(st[k].peak > 0.3f && st[k].peak <= 1.0f, "%d Hz: level %.3f", rates[k], st[k].peak);
	}
	for(int k=1;k<5;k++)
	{
		CHECK(fabsf(st[k].lenMs - st[0].lenMs) < st[0].lenMs*0.03f + 3, "%d Hz: length matches 44.1k (%.0f vs %.0f ms)", rates[k], st[k].lenMs, st[0].lenMs);
		CHECK(fabsf(st[k].f1 - st[0].f1) < st[0].f1*0.03f + 1, "%d Hz: body pitch matches 44.1k (%.1f vs %.1f Hz)", rates[k], st[k].f1, st[0].f1);
	}
	/* centre pan: both sides equal-ish (sqrt(64/127) vs sqrt(63/127)) */
	{
		float pl=0, pr=0; for(int i=0;i<N[0];i++){ if(fabsf(L[0][i])>pl) pl=fabsf(L[0][i]); if(fabsf(R[0][i])>pr) pr=fabsf(R[0][i]); }
		CHECK(fabsf(pl-pr) < 0.02f, "centre pan L %.3f R %.3f", pl, pr);
	}

	/* every parameter at min and max must stay finite and bounded */
	{
		int bad = 0;
		for(int id=0; id<KP_NUM; id++)
			for(int which=0; which<2; which++)
			{
				int params[] = { id, which ? lxk_params[id].maxRaw : 0, -1 };
				float *l,*r; int n = renderHit(48000, params, &l, &r, 5);
				Stats s = analyse(l, n, 48000);
				if(s.nan || s.peak > 1.01f) { printf("   param %s=%d: nan %d peak %.3f\n", lxk_params[id].symbol, params[1], s.nan, s.peak); bad++; }
				free(l); free(r);
			}
		CHECK(bad == 0, "all parameters at min/max render finite audio");
	}

	/* factory presets: finite, audible, and a kick (under 1.5 s) */
	{
		int bad = 0;
		for(int p=0; p<lxk_numFactoryPresets; p++)
		{
			uint8_t raw[KP_NUM]; lxk_presetValues(p, raw);
			int params[2*KP_NUM+1]; for(int i=0;i<KP_NUM;i++){ params[2*i]=i; params[2*i+1]=raw[i]; } params[2*KP_NUM] = -1;
			float *l,*r; int n = renderHit(48000, params, &l, &r, 20);
			Stats s = analyse(l, n, 48000);
			printf("   preset %-12s peak %.3f length %4.0f ms\n", lxk_factoryPresets[p].name, s.peak, s.lenMs);
			if(s.nan || s.peak < 0.1f || s.peak > 1.f || s.lenMs > 1500.f) bad++;
			free(l); free(r);
		}
		CHECK(bad == 0, "%d factory presets render a kick", lxk_numFactoryPresets);
	}

	/* a few sound variations to listen to */
	{
		int click[] = { KP_TRANS_WAVE, 2, KP_TRANS_VOL, 110, KP_TRANS_FREQ, 40, -1 };
		int fm[]    = { KP_FM_AMOUNT, 70, KP_FM_FREQ, 63+19, KP_MOD_WAVE, 0, -1 };
		int lofi[]  = { KP_DECIMATION, 40, KP_DRIVE, 110, KP_FILTER_FREQ, 70, KP_FILTER_RESO, 90, -1 };
		int boom[]  = { KP_DECAY, 70, KP_AMP_SLOPE, 80, KP_COARSE, 63-36, KP_MOD_AMOUNT, 60, KP_PITCH_DECAY, 40, KP_DRIVE, 30, -1 };
		const int* sets[] = { click, fm, lofi, boom }; const char* names[] = { "click","fm","lofi","boom" };
		for(int k=0;k<4;k++)
		{
			float *l,*r; int n = renderHit(48000, sets[k], &l, &r, 10);
			Stats s = analyse(l, n, 48000);
			char path[64]; snprintf(path,sizeof path,"kick_%s_48000.wav",names[k]);
			writeWav(path,l,r,n,48000);
			CHECK(!s.nan && s.peak > 0.05f && s.peak <= 1.f, "%s: peak %.3f length %.0f ms", names[k], s.peak, s.lenMs);
			free(l); free(r);
		}
	}

	/* LFO on cutoff and velocity on decay: must change the sound */
	{
		int lfo[] = { KP_LFO_TARGET, 20 /* Cutoff */, KP_LFO_AMOUNT, 127, KP_LFO_FREQ, 60, KP_FILTER_FREQ, 64, -1 };
		float *l,*r; int n = renderHit(48000, lfo, &l, &r, 5);
		float *l2,*r2; int params2[] = { KP_FILTER_FREQ, 64, -1 }; renderHit(48000, params2, &l2, &r2, 5);
		double diff=0; for(int i=0;i<n;i++) diff += fabs(l[i]-l2[i]);
		CHECK(lxk_targets[20] == KP_FILTER_FREQ && diff > 1.0, "LFO modulates the cutoff (diff %.1f)", diff);
		free(l); free(r); free(l2); free(r2);
	}

	/* parameter lock: decay locked to 100 makes the hit longer */
	{
		static LxKickEngine e; lxk_init(&e, 48000);
		const int n = 48000;
		float* l = calloc(n,4); float* r = calloc(n,4);
		uint8_t lt[2] = { 6 /* Decay */, 0 }; uint8_t lv[2] = { 100, 0 };
		lxk_trigger(&e, 127, 60, lt, lv);
		lxk_render(&e, l, r, n);
		Stats s = analyse(l, n, 48000);
		CHECK(lxk_targets[6] == KP_DECAY && s.lenMs > st[1].lenMs*1.5f, "parameter lock on decay: %.0f ms vs %.0f ms", s.lenMs, st[1].lenMs);
		writeWav("kick_lock_decay_48000.wav", l, r, n, 48000);
		free(l); free(r);
	}

	/* trigger timing: the hit starts exactly at the trigger sample */
	{
		static LxKickEngine e; lxk_init(&e, 48000);
		float l[2000], r[2000];
		lxk_render(&e, l, r, 37);          /* mid block */
		lxk_trigger(&e, 127, 60, NULL, NULL);
		lxk_render(&e, l, r, 2000);
		int first = -1; for(int i=0;i<2000;i++) if(fabsf(l[i])>1e-4f){ first=i; break; }
		CHECK(first >= 0 && first <= 2, "hit starts at the trigger (first sample %d)", first);
	}

	/* sequencer: flams, shift, probability */
	{
		LxkSeq s; lxkseq_init(&s);
		for(int i=0;i<64;i++) s.pattern.steps[i].active = 0;
		s.pattern.length = 16;
		s.pattern.steps[0].active = 1;                               /* plain */
		s.pattern.steps[4].active = 1; s.pattern.steps[4].flam = 3;  /* x4 */
		s.pattern.steps[8].active = 1; s.pattern.steps[8].shift = 7+4; /* +4 => 12 pulses late */
		s.pattern.steps[12].active = 1; s.pattern.steps[12].shift = 7-2; /* -2 => 6 pulses early */
		TrigLog log; memset(&log,0,sizeof log);
		lxkseq_locate(&s, 0);
		for(int g=0; g<16*24; g++)
		{
			int step = g/24, k = g%24;
			if(k==0 && g>0) lxkseq_enterStep(&s, step);
			log.cur = g;
			lxkseq_processPulse(&s, (uint8_t)k, onTrig, &log);
		}
		printf("   triggers at pulses:"); for(int i=0;i<log.count;i++) printf(" %d", log.times[i]); printf("\n");
		int expect[] = { 0, 96, 102, 108, 114, 204, 282 };
		int ok = log.count == 7; for(int i=0;ok && i<7;i++) ok = log.times[i]==expect[i];
		CHECK(ok, "flam x4, shift +4 and shift -2 land on the right pulses");

		/* probability 50 % plays about half the time */
		lxkseq_init(&s);
		for(int i=0;i<64;i++) { s.pattern.steps[i].active = 1; s.pattern.steps[i].prob = 50; }
		memset(&log,0,sizeof log);
		int plays = 0;
		lxkseq_locate(&s, 0);
		for(int bar=0; bar<64; bar++)
			for(int g=0; g<16*24; g++)
			{
				if(g%24==0) lxkseq_enterStep(&s, g/24);
				log.count = 0;
				lxkseq_processPulse(&s, (uint8_t)(g%24), onTrig, &log);
				plays += log.count;
			}
		CHECK(plays > 1024*0.4 && plays < 1024*0.6, "probability 50%%: %d of 1024 steps played", plays);

		/* euclidean rhythms */
		{
			LxkPattern e; lxkseq_initPattern(&e);
			char got[3][20]; const char* want[3] = { "x..x..x.", "x.x.x.x.x.x.x.x.", "x.x..x.." };
			int lens[3] = { 8, 16, 8 }, hits[3] = { 3, 8, 3 }, rots[3] = { 0, 0, 2 };
			int okE = 1;
			for(int t=0;t<3;t++)
			{
				lxkseq_euclid(&e, lens[t], hits[t], rots[t]);
				for(int i=0;i<lens[t];i++) got[t][i] = e.steps[i].active ? 'x' : '.';
				got[t][lens[t]] = 0;
				printf("   euclid(%d,%d) rot %d: %s\n", hits[t], lens[t], rots[t], got[t]);
				okE = okE && strcmp(got[t], want[t]) == 0;
			}
			CHECK(okE, "euclidean patterns (tresillo, 8 of 16, rotation)");
		}

		/* serialisation round trip */
		char buf[4096]; LxkPattern p2;
		s.pattern.steps[3].lockTarget[0] = 6; s.pattern.steps[3].lockValue[0] = 99; s.pattern.length = 23;
		int n = lxkseq_serialize(&s.pattern, buf, sizeof buf);
		int okd = n > 0 && lxkseq_deserialize(&p2, buf) && memcmp(&p2, &s.pattern, sizeof p2) == 0;
		CHECK(okd, "pattern state round trip (%d bytes)", n);
	}

	printf("%s (%d failures)\n", failures ? "FAILED" : "PASSED", failures);
	return failures ? 1 : 0;
}
