// Host test of include/sbc.hpp: encodes sine waves and checks them with ffmpeg's SBC decoder (needs ffmpeg).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
#include "../include/sbc.hpp"
int main(int argc,char** argv){
 const char* dir=argc>1?argv[1]:"/tmp";
 sbc::Encoder e;e.freq=2;e.bitpool=35;
 const unsigned sr=44100,n=sr*2;
 std::vector<int16_t> pcm(n*2);
 for(unsigned i=0;i<n;++i){pcm[2*i]=int16_t(lround(8000*sin(2*M_PI*440*i/sr)));pcm[2*i+1]=int16_t(lround(6000*sin(2*M_PI*1000*i/sr)));}
 std::vector<uint8_t> out;uint8_t fr[200];
 for(unsigned f=0;f+128<=n;f+=128){unsigned len=e.encode(&pcm[f*2],fr);if(len!=82){printf("bad frame length %u\n",len);return 1;}out.insert(out.end(),fr,fr+len);}
 char p[256];snprintf(p,sizeof p,"%s/sbct.sbc",dir);FILE* fp=fopen(p,"wb");fwrite(out.data(),1,out.size(),fp);fclose(fp);
 char cmd[512];snprintf(cmd,sizeof cmd,"ffmpeg -y -loglevel error -f sbc -i %s/sbct.sbc -f s16le -ac 2 %s/sbct.raw",dir,dir);
 if(system(cmd)!=0){printf("ffmpeg could not decode the frames\n");return 1;}
 snprintf(p,sizeof p,"%s/sbct.raw",dir);fp=fopen(p,"rb");std::vector<int16_t> dec(n*2+4000);size_t got=fread(dec.data(),2,dec.size(),fp);fclose(fp);
 got/=2;
 double best=1e30;unsigned bd=0;
 for(unsigned d=0;d<400;++d){double err=0,sig=0;for(unsigned i=0;i<30000;++i){double a=dec[2*(i+d)],b=pcm[2*i];err+=(a-b)*(a-b);sig+=b*b;}if(err<best){best=err;bd=d;}}
 double sig=0;for(unsigned i=0;i<30000;++i)sig+=double(pcm[2*i])*pcm[2*i];
 double snr=10*log10(sig/best);
 printf("frames %zu, decoded %zu samples, delay %u, SNR %.1f dB\n",out.size()/82,got,bd,snr);
 if(snr<40){printf("SNR too low\n");return 1;}
 printf("SBC encoder test passed\n");return 0;
}
