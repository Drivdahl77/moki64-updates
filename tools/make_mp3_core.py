# Makes include/mp3_core.hpp from minimp3.h (github.com/lieff/minimp3, public domain): python3 tools/make_mp3_core.py minimp3.h include/mp3_core.hpp
import re
import sys
L=open(sys.argv[1]).read().split('\n')
def strip(c):return re.sub(r'/\*.*?\*/','',c).strip()
V={'HAVE_SIMD':0,'HAVE_SSE':0,'HAVE_ARMV6':0}
def cond(k,c):
    if k=='if':
        if c in V:return V[c]
        if '__clang__' in c:return 1
        raise SystemExit('if '+c)
    d=1 if c=='MINIMP3_ONLY_MP3' else 0
    return d if k=='ifdef' else 1-d
# parts: macros 49..86, then 206..end-of-implementation
def run(a,b):
    out=[];st=[]
    for l in L[a:b]:
        m=re.match(r'\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)',l)
        if m:
            k,c=m[1],strip(m[2])
            if k in('ifdef','ifndef','if'):st.append(cond(k,c))
            elif k=='else':st[-1]=1-st[-1]
            elif k=='endif':st.pop()
            else:raise SystemExit(l)
            continue
        if all(st):out.append(l)
    return out
i0=next(i for i,l in enumerate(L) if l.startswith('#define MAX_L3_FRAME_PAYLOAD'));i1=next(i for i,l in enumerate(L) if l.startswith('#if !defined(MINIMP3_NO_SIMD)'))
j0=next(i for i,l in enumerate(L) if l.startswith('} bs_t;'));
while not L[j0].startswith('typedef struct'):j0-=1
j1=next(i for i,l in enumerate(L) if l.startswith('static int hdr_is_null('))
t='\n'.join(run(j0,j1))
def cut(name):   # drop a function together with its comment
    global t
    i=t.index(name);i=t.rindex('\n',0,i)+1;j=t.index('\n}\n',i)+3
    k=t.rfind('/**',0,i)
    if k>=0 and t.find('*/',k)+3>=i-1:i=k
    t=t[:i]+t[j:]
# types nobody needs
a=t.index('typedef struct\n{\n    float scf[3*64];');b=t.index('typedef struct\n{\n    const uint8_t *sfbtab;');t=t[:a]+t[b:]
i=t.index('static float L3_ldexp_q2');j=t.index('\n}\n',i)+3
t=t[:i]+'''/* MOKI: y divided by the fourth root of two, exp_q2 times */
static Fx L3_ldexp_q2(Fx y, int exp_q2)
{
    static constexpr Fx g_expfrac[4] = { 1.0,0.8408964152537145,0.7071067811865476,0.5946035575013605 };
    if (exp_q2 >= 63*4)
        return Fx(0);
    y *= g_expfrac[exp_q2 & 3];
    y.v >>= exp_q2 >> 2;
    return y;
}
'''+t[j:]
i=t.index('static int16_t mp3d_scale_pcm');j=t.index('\n}\n',i)+3
t=t[:i]+'''static int16_t mp3d_scale_pcm(Fx sample)
{
    const int64_t s = (sample.v + (int64_t(1) << 43)) >> 44;
    return s > 32767 ? 32767 : s < -32768 ? -32768 : (int16_t)s;
}
'''+t[j:]
t=re.sub(r'static const float\b','static constexpr Fx',t)
t=t.replace('const float','const Fx').replace('sizeof(float)','sizeof(Fx)')
def rep(a,b,n=1):
    global t
    if t.count(a)!=n:raise SystemExit('%d of %s'%(t.count(a),a))
    t=t.replace(a,b)
rep('frac = (float)((x & 63) - sign) / ((x & ~63) + sign);','frac.v = int64_t((uint64_t)(int64_t)((x & 63) - sign) << 44) / ((x & ~63) + sign);')
rep('s = HDR_TEST_MS_STEREO(hdr) ? 1.41421356f : 1;','s = HDR_TEST_MS_STEREO(hdr) ? Fx(1.41421356237) : Fx(1);')
rep('(1.f + frac*((4.f/3) + frac*(2.f/9)))','(Fx(1) + frac*(Fx(4.0/3) + frac*Fx(2.0/9)))')
rep('memset(lins + 15*64, 0, sizeof(Fx)*64*nbands); /* zero workspace so no uninitialized floats reach qmf_state */','memset(lins + 15*64, 0, sizeof(Fx)*64*nbands);')
t=re.sub(r'\bfloat\b','Fx',t)
t=re.sub(r'(?<![\w.])(\d+\.\d*(?:e-?\d+)?)f\b',r'\1',t)
t=re.sub(r'\*(0\.\d+|\d\.\d+)(?=[;\s])',r'*Fx(\1)',t)
t=t.replace('memcpy(','__builtin_memcpy(').replace('memmove(','__builtin_memmove(').replace('memset(','__builtin_memset(')
t=re.sub(r'\n{3,}','\n\n',t)
# the Huffman tables stand on their own: include/mp3_make.hpp turns them around to make MP3s
hoist=[]
for n in('static const int16_t tabs[]','static const uint8_t tab32[]','static const uint8_t tab33[]','static const int16_t tabindex[','static const uint8_t g_linbits[]'):
    i=t.index('    '+n);j=t.index('};\n',i)+3;hoist.append(t[i+4:j]);t=t[:i]+t[j:]
i=t.index('static void L3_huffman(');t=t[:i]+''.join(hoist)+'\n'+t[i:]
mac='\n'.join(L[i0:i1]).replace('MAX_FREE_FORMAT_FRAME_SIZE','2304')
names=re.findall(r'#define (\w+)',mac+'\n'+t)
t=t.replace('memcpy(L3','memcpy(L3')
for d in('hdr_is',):pass
state='''typedef struct
{
    Fx mdct_overlap[2][9*32], qmf_state[15*2*32];
    int reserv;
    unsigned char header[4], reserv_buf[511];
} mp3dec_t;

typedef int16_t mp3d_sample_t;
'''
frame='''
/* MOKI: decodes exactly one frame of frame_size bytes. False: nothing came out of it (the frames before it are missing, or it is damaged). */
static bool L3_frame(mp3dec_t *dec, mp3dec_scratch_t *s, const uint8_t *hdr, int frame_size, mp3d_sample_t *pcm)
{
    bs_t bs_frame[1];
    const int channels = HDR_IS_MONO(hdr) ? 1 : 2;
    __builtin_memset(s->ist_pos, 0, sizeof(s->ist_pos));
    __builtin_memcpy(dec->header, hdr, HDR_SIZE);
    bs_init(bs_frame, hdr + HDR_SIZE, frame_size - HDR_SIZE);
    if (HDR_IS_CRC(hdr))
        get_bits(bs_frame, 16);
    const int main_data_begin = L3_read_side_info(bs_frame, s->gr_info, hdr);
    if (main_data_begin < 0 || bs_frame->pos > bs_frame->limit)
    {
        __builtin_memset(dec, 0, sizeof(*dec));
        return false;
    }
    const bool success = L3_restore_reservoir(dec, bs_frame, s, main_data_begin);
    if (success)
    {
        for (int igr = 0; igr < (HDR_TEST_MPEG1(hdr) ? 2 : 1); igr++, pcm += 576*channels)
        {
            __builtin_memset(s->grbuf, 0, sizeof(s->grbuf));
            L3_decode(dec, s, s->gr_info + igr*channels, channels);
            mp3d_synth_granule(dec->qmf_state, s->grbuf[0], 18, channels, pcm, s->syn[0]);
        }
    }
    L3_save_reservoir(dec, s);
    return success;
}
'''
head='''// The MP3 decoder (0.86.0), Layer III only: minimp3 (https://github.com/lieff/minimp3), which its authors gave to the public domain (CC0 1.0), changed for MOKI:
// it counts in whole numbers (Fx) because the kernel may not use the processor's floating point, and the parts for other sounds are left out.
// Made by tools/make_mp3_core.py. include/mp3.hpp is what the rest of MOKI uses.
#pragma once
#include <stdint.h>
namespace mp3core{
// A number with 44 bits behind the point (a loud song has factors as small as a millionth, times values up to 165140). Overflow, which only a damaged song brings about, wraps around and does no harm.
struct Fx{
 int64_t v;
 Fx()=default;
 constexpr Fx(int x):v(int64_t(uint64_t(int64_t(x))<<44)){}
 consteval Fx(double x):v(int64_t(x*17592186044416.0+(x<0?-0.5:0.5))){}
 static constexpr Fx raw(uint64_t x){Fx r(0);r.v=int64_t(x);return r;}
 friend constexpr Fx operator+(Fx a,Fx b){return raw(uint64_t(a.v)+uint64_t(b.v));}
 friend constexpr Fx operator-(Fx a,Fx b){return raw(uint64_t(a.v)-uint64_t(b.v));}
 friend constexpr Fx operator*(Fx a,Fx b){return raw(uint64_t((__int128(a.v)*b.v)>>44));}
 friend constexpr Fx operator*(Fx a,int b){return raw(uint64_t(a.v)*uint64_t(int64_t(b)));}
 constexpr Fx operator-()const{return raw(0-uint64_t(v));}
 Fx& operator+=(Fx b){return *this=*this+b;}Fx& operator-=(Fx b){return *this=*this-b;}Fx& operator*=(Fx b){return *this=*this*b;}
 friend constexpr bool operator!=(Fx a,int b){return a.v!=Fx(b).v;}
};
'''
out=head+mac+'\n'+state+'\n'+t.rstrip()+'\n'+frame+'\n'+'\n'.join('#undef '+n for n in dict.fromkeys(names))+'\n}\n'
open(sys.argv[2],'w').write(out)
