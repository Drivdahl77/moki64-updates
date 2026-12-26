/* A pretend Realtek ALC257 for testing MOKI 64: the nodes, connections and amplifiers of the real one (from a codec dump), everything
 * asleep and muted at the start. The built-in microphone (0x12) hears 440 Hz on the left and 554 Hz on the right, the jack (0x19) 1000 Hz.
 * What the DAC gets goes to the file named by MOKI_OUT. MOKI_VERBOSE prints the commands. */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "qemu/module.h"
#include "hw/qdev-properties.h"
#include "intel-hda.h"
#include <math.h>
typedef struct { int nid; uint32_t wcap, pincap, cfg, ampin, ampout; int n; int conn[8]; } Node;
#define PINAMP ((3u<<8)|(0x27u<<16))
#define MIXAMP (1u<<31)
#define ADCAMP (0x17u|(0x3fu<<8)|(2u<<16)|(1u<<31))
#define DACAMP (0x57u|(0x57u<<8)|(2u<<16))
static const Node nodes[] = {
 {0x02,0x00041d,0,0,0,DACAMP,0,{0}}, {0x03,0x00041d,0,0,0,DACAMP,0,{0}}, {0x06,0x000611,0,0,0,0,0,{0}},
 {0x07,0x10051b,0,0,ADCAMP,0,1,{0x24}}, {0x08,0x10051b,0,0,ADCAMP,0,1,{0x23}}, {0x09,0x10051b,0,0,ADCAMP,0,1,{0x22}},
 {0x0a,0xf00000,0,0,0,0,0,{0}},
 {0x12,0x40040b,0x20,0x90a60120,PINAMP,0,0,{0}}, {0x13,0x40040b,0x20,0x40000000,PINAMP,0,0,{0}},
 {0x14,0x40058d,0x10014,0x90170110,0,MIXAMP,1,{0x02}}, {0x18,0x40048b,0x3724,0x411111f0,PINAMP,0,0,{0}},
 {0x19,0x40048b,0x3724,0x04a11030,PINAMP,0,0,{0}}, {0x1a,0x40048b,0x3724,0x411111f0,PINAMP,0,0,{0}},
 {0x1b,0x40058f,0x13734,0x411111f0,PINAMP,MIXAMP,2,{2,3}}, {0x1d,0x400400,0x20,0x40661b45,0,0,0,{0}}, {0x1e,0x400501,0x10,0x411111f0,0,0,1,{6}},
 {0x21,0x40058d,0x1001c,0x0421101f,0,MIXAMP,2,{2,3}},
 {0x22,0x20010b,0,0,MIXAMP,0,6,{0x18,0x19,0x1a,0x1b,0x1d,0x13}}, {0x23,0x20010b,0,0,MIXAMP,0,6,{0x18,0x19,0x1a,0x1b,0x1d,0x12}}, {0x24,0x300101,0,0,0,0,2,{0x12,0x13}},
};
#define TYPE_MOKI_ALC257 "moki-alc257"
OBJECT_DECLARE_SIMPLE_TYPE(Alc, MOKI_ALC257)
struct Alc {
    HDACodecDevice hda;
    uint8_t power[64], pinctl[64], sel[64], eapd[64], strm[64], in[64][8], out[64];
    uint16_t fmt[64];
    bool run_in[16], run_out[16];
    QEMUTimer *t;
    int64_t last;
    double left;
    uint64_t in_n;
    int verbose;
    FILE *f;
};
static const Node *find(uint32_t nid)
{
    for (unsigned i = 0; i < ARRAY_SIZE(nodes); ++i) {
        if (nodes[i].nid == nid) {
            return &nodes[i];
        }
    }
    return NULL;
}
static double db(double x) { return pow(10, x / 20); }
/* what node nid hears, for one frame */
static void hear(Alc *a, int nid, uint64_t k, double *l, double *r, int depth)
{
    const Node *n = find(nid);
    *l = *r = 0;
    if (!n || depth > 4 || a->power[nid]) {
        return;
    }
    const int ty = (n->wcap >> 20) & 15;
    if (ty == 4) {
        if (!(a->pinctl[nid] & 0x20)) {
            return;
        }
        const double t = 2 * M_PI * k / 48000.0, g = 300 * db(10 * (a->in[nid][0] & 3));
        if (nid == 0x12) {
            *l = g * sin(440 * t);
            *r = g * sin(554 * t);
        } else if (nid == 0x19 && (a->pinctl[nid] & 7)) {   /* no bias voltage, no sound */
            *l = *r = g * sin(1000 * t);
        }
        return;
    }
    for (int i = 0; i < n->n; ++i) {
        double x, y;
        if (ty != 2 && n->n > 1 && i != a->sel[nid]) {
            continue;
        }
        if ((ty == 2 || ty == 1) && (a->in[nid][ty == 2 ? i : 0] & 0x80)) {
            continue;
        }
        hear(a, n->conn[i], k, &x, &y, depth + 1);
        *l += x;
        *r += y;
    }
    if (ty == 1) {
        const double g = db(0.75 * ((a->in[nid][0] & 0x7f) - 0x17));
        *l *= g;
        *r *= g;
    }
}
static int16_t clip(double v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)lrint(v); }
static void tick(void *o)
{
    static int16_t b[4800 * 2];
    Alc *a = o;
    const int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    a->left += (now - a->last) * 48000.0 / 1e9;
    a->last = now;
    int n = (int)a->left;
    a->left -= n;
    if (n > 4800) {
        n = 4800;
    }
    for (int nid = 7; nid <= 9; ++nid) {
        const int s = a->strm[nid] >> 4;
        if (!s || !a->run_in[s] || a->power[nid] || a->fmt[nid] != 0x11) {
            continue;
        }
        for (int i = 0; i < n; ++i) {
            double l, r;
            hear(a, nid, a->in_n + i, &l, &r, 0);
            b[2 * i] = clip(l);
            b[2 * i + 1] = clip(r);
        }
        hda_codec_xfer(&a->hda, s, false, (uint8_t *)b, n * 4);
    }
    a->in_n += n;
    for (int nid = 2; nid <= 3; ++nid) {
        const int s = a->strm[nid] >> 4;
        if (!s || !a->run_out[s] || a->power[nid]) {
            continue;
        }
        memset(b, 0, sizeof b);
        hda_codec_xfer(&a->hda, s, true, (uint8_t *)b, n * 4);
        if (!a->f && getenv("MOKI_OUT")) {
            a->f = fopen(getenv("MOKI_OUT"), "wb");
        }
        if (a->f) {
            fwrite(b, 4, n, a->f);
            fflush(a->f);
        }
    }
    timer_mod(a->t, now + 2000000);
}
static void command(HDACodecDevice *h, uint32_t nid, uint32_t d)
{
    Alc *a = MOKI_ALC257(h);
    uint32_t v, p, r = 0;
    if ((d & 0x70000) == 0x70000) {
        v = (d >> 8) & 0xfff;
        p = d & 0xff;
    } else {
        v = (d >> 8) & 0xf00;
        p = d & 0xffff;
    }
    const Node *n = find(nid);
    nid &= 63;
    if (a->verbose && (v & 0xf00) != 0xf00) {
        fprintf(stderr, "ALC nid %02x verb %03x %04x\n", nid, v, p);
    }
    switch (v) {
    case 0xf00:
        if (nid == 0) {
            r = p == 0 ? 0x10ec0257 : p == 2 ? 0x100001 : p == 4 ? 0x00010001 : 0;
        } else if (nid == 1) {
            r = p == 4 ? 0x00020023 : p == 5 ? 1 : p == 0xa ? 0x000e0560 : p == 0xb ? 1 : 0;
        } else if (n) {
            r = p == 9 ? n->wcap : p == 0xc ? n->pincap : p == 0xd ? n->ampin : p == 0x12 ? n->ampout : p == 0xe ? n->n :
                p == 0xa ? 0x000e0560 : p == 0xb ? 1 : p == 0xf ? 0x8000000f : 0;
        } else {
            r = p == 9 ? 0xf00000 : 0;
        }
        break;
    case 0xf02:
        for (int i = 0; n && i < 4 && (int)p + i < n->n; ++i) {
            r |= (uint32_t)n->conn[p + i] << (8 * i);
        }
        break;
    case 0xf1c: r = n ? n->cfg : 0; break;
    case 0xf01: r = a->sel[nid]; break;
    case 0x701: a->sel[nid] = p; break;
    case 0xf05: r = a->power[nid] | a->power[nid] << 4; break;
    case 0x705: a->power[nid] = p & 3; break;
    case 0xf07: r = a->pinctl[nid]; break;
    case 0x707: a->pinctl[nid] = p; break;
    case 0xf0c: r = a->eapd[nid]; break;
    case 0x70c: a->eapd[nid] = p; break;
    case 0xf06: r = a->strm[nid]; break;
    case 0x706: a->strm[nid] = p; break;
    case 0x200: a->fmt[nid] = p; break;
    case 0xa00: r = a->fmt[nid]; break;
    case 0x300:
        if (p & 0x4000) {
            a->in[nid][(p >> 8) & 7] = p & 0xff;
        }
        if (p & 0x8000) {
            a->out[nid] = p & 0xff;
        }
        break;
    case 0xb00: r = (p & 0x8000) ? a->out[nid] : a->in[nid][p & 7]; break;
    }
    hda_codec_response(h, true, r);
}
static void stream(HDACodecDevice *h, uint32_t s, bool run, bool out)
{
    Alc *a = MOKI_ALC257(h);
    (out ? a->run_out : a->run_in)[s & 15] = run;
}
static void fall_asleep(Alc *a)
{
    memset(a->power, 3, sizeof a->power);
    memset(a->pinctl, 0, sizeof a->pinctl);
    memset(a->sel, 0, sizeof a->sel);
    memset(a->in, 0x80, sizeof a->in);
    memset(a->strm, 0, sizeof a->strm);
    a->sel[0x24] = 1;                       /* the selector points at the wrong microphone */
    for (int i = 7; i < 10; ++i) {
        a->in[i][0] = 0x97;
    }
    for (int i = 0x12; i < 0x1c; ++i) {
        a->in[i][0] = 0;
    }
}
static void init(HDACodecDevice *h, Error **e)
{
    Alc *a = MOKI_ALC257(h);
    fall_asleep(a);
    a->verbose = getenv("MOKI_VERBOSE") != NULL;
    a->last = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    a->t = timer_new_ns(QEMU_CLOCK_VIRTUAL, tick, a);
    timer_mod(a->t, a->last + 2000000);
}
static void rst(DeviceState *d) { fall_asleep(MOKI_ALC257(d)); }
static void cls(ObjectClass *k, void *data)
{
    HDACodecDeviceClass *c = HDA_CODEC_DEVICE_CLASS(k);
    c->init = init;
    c->command = command;
    c->stream = stream;
    device_class_set_legacy_reset(DEVICE_CLASS(k), rst);
}
static const TypeInfo info = {.name = TYPE_MOKI_ALC257, .parent = TYPE_HDA_CODEC_DEVICE, .instance_size = sizeof(Alc), .class_init = cls};
static void reg(void) { type_register_static(&info); }
type_init(reg)
