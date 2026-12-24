// The Wi-Fi data framing of the AIC8800DC, as seen in Joe's recording. No kernel dependencies, so the host tests it
// against the recording byte for byte (tests/aicframe.cpp). Included inside namespace usbx.
// TX: [total length 2][type 1 = data][0] [packet length 2][0 0][status address 4][dst 6][src 6][ethertype 2 big-endian]
//     [access class][tid][vif][station][flags 2] [payload...] (padded to a multiple of 4 when a status address is given).
// RX: [length 2][type][0] ... 60 bytes in all, then an 802.11 frame of `length` bytes (the card decrypts it).
unsigned aic_build_tx(uint8_t* b,const uint8_t* dst,const uint8_t* src,uint16_t ethertype,const uint8_t* payload,unsigned plen,uint32_t status_addr,unsigned sta,unsigned ac=1,unsigned tid=0){
 // Linux pads to a multiple of 4 only when it asks for a confirmation (status address set): as seen in the recording.
 const unsigned raw=32+plen,total=status_addr?((raw+3)&~3u):raw;
 for(unsigned i=0;i<total;++i)b[i]=0;
 b[0]=uint8_t(total);b[1]=uint8_t(total>>8);b[2]=1;b[3]=0;
 b[4]=uint8_t(plen);b[5]=uint8_t(plen>>8);
 b[8]=uint8_t(status_addr);b[9]=uint8_t(status_addr>>8);b[10]=uint8_t(status_addr>>16);b[11]=uint8_t(status_addr>>24);
 for(unsigned i=0;i<6;++i){b[12+i]=dst[i];b[18+i]=src[i];}
 b[24]=uint8_t(ethertype>>8);b[25]=uint8_t(ethertype);
 b[26]=uint8_t(ac);b[27]=uint8_t(tid);b[28]=0;b[29]=uint8_t(sta);
 for(unsigned i=0;i<plen;++i)b[32+i]=payload[i];
 return total;
}
// Turns what the card delivered (802.11 frames, already decrypted, in one or more packets) into Ethernet
// frames: callback(dst,src,ethertype,payload,len).
template<class F> void aic_rx_frames(const uint8_t* d,unsigned n,F cb){
 for(unsigned p=0;p+4<=n;){
  const unsigned L=d[p]|(d[p+1]<<8),type=d[p+2];
  if(type&0x10){p+=(L+4+3)&~3u;continue;}                                         // command answers and confirmations
  const unsigned total=L+60;
  if(p+total>n)break;
  const uint8_t* f=d+p+60;
  p+=(total+3)&~3u;
  if(L<24||(f[0]&0x0c)!=0x08)continue;                                           // data frames only
  const unsigned sub=f[0]>>4,fc1=f[1];
  if(sub&4)continue;                                                             // no data (null frames)
  if((fc1&3)!=2)continue;                                                        // only frames from the access point
  const bool qos=sub&8;unsigned hdr=qos?26:24;
  if(qos&&(fc1&0x80))hdr+=4;
  if(fc1&0x40)hdr+=8;                                                            // CCMP header is left in place by the card
  if(L<hdr+8)continue;
  const uint8_t* da=f+4;const uint8_t* sa=f+16;
  const uint8_t* pl=f+hdr;unsigned pn=L-hdr;
  if(qos&&(f[24]&0x80)){                                                         // A-MSDU: several frames in one
   while(pn>=14){
    const unsigned len=(unsigned(pl[12])<<8)|pl[13];
    if(14+len>pn)break;
    if(len>=8&&pl[14]==0xaa&&pl[15]==0xaa&&pl[16]==3)cb(pl,pl+6,(unsigned(pl[20])<<8)|pl[21],pl+22,len-8);
    const unsigned adv=(14+len+3)&~3u;if(adv>=pn)break;pl+=adv;pn-=adv;
   }
  }else if(pl[0]==0xaa&&pl[1]==0xaa&&pl[2]==3){
   cb(da,sa,(unsigned(pl[6])<<8)|pl[7],pl+8,pn-8);
  }
 }
}

