// Host test for include/clock.hpp: time zones, daylight saving and clock text.
// Build: g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/clock.cpp -o build/clock-test
#include "clock.hpp"
#include "clock_vectors.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
static int64_t utc(int y,unsigned m,unsigned d,unsigned h,unsigned mi=0,unsigned s=0){return clk::days_from_civil(y,m,d)*86400+h*3600+mi*60+s;}
static std::string local(unsigned zone,int64_t t,bool h24=false){
 const clk::Zone& z=clk::zones[zone];const clk::Civil c=clk::civil(clk::to_local(z,t));
 return std::string(clk::short_date(c).s)+" "+clk::time_text(c,h24).s+" "+clk::abbreviation(z,t);
}
int main(){
 // the calendar, against known days
 CHECK(clk::days_from_civil(1970,1,1)==0&&clk::days_from_civil(2000,3,1)==11017);
 for(int64_t d=-800000;d<800000;d+=7){const clk::Civil c=clk::civil(d*86400);CHECK(clk::days_from_civil(c.year,c.month,c.day)==d);}
 CHECK(clk::civil(0).weekday==4);                                   // a Thursday
 { const clk::Civil c=clk::civil(utc(2026,11,21,21,5,7));CHECK(c.year==2026&&c.month==11&&c.day==21&&c.hour==21&&c.minute==5&&c.second==7&&c.weekday==6);}
 CHECK(clk::sunday(2026,3,2)==8&&clk::sunday(2026,11,1)==1&&clk::sunday(2026,3,0)==29&&clk::sunday(2026,10,0)==25&&clk::sunday(2024,2,0)==25);
 // Denver, today and in summer, and the changes
 CHECK(local(4,utc(2026,11,21,21,5))=="Sat Nov 21 2:05 PM MST");
 CHECK(local(4,utc(2026,11,21,21,5),true)=="Sat Nov 21 14:05 MST");
 CHECK(local(4,utc(2026,7,4,18,0))=="Sat Jul 4 12:00 PM MDT");
 CHECK(local(4,utc(2026,3,8,8,59,59))=="Sun Mar 8 1:59 AM MST"&&local(4,utc(2026,3,8,9))=="Sun Mar 8 3:00 AM MDT");
 CHECK(local(4,utc(2026,11,1,7,59,59))=="Sun Nov 1 1:59 AM MDT"&&local(4,utc(2026,11,1,8))=="Sun Nov 1 1:00 AM MST");
 CHECK(local(5,utc(2026,7,4,18,0))=="Sat Jul 4 11:00 AM MST");      // Arizona keeps standard time
 CHECK(local(0,utc(2026,1,1,0,0))=="Thu Jan 1 12:00 AM UTC");
 CHECK(local(12,utc(2026,3,29,0,59))=="Sun Mar 29 12:59 AM GMT"&&local(12,utc(2026,3,29,1))=="Sun Mar 29 2:00 AM BST");
 CHECK(local(17,utc(2026,1,1,0,0),true)=="Thu Jan 1 05:30 IST");
 CHECK(local(9,utc(2026,1,1,12,0),true)=="Thu Jan 1 08:30 NST");
 // every vector from the IANA database
 unsigned n=0;
 for(const auto& v:clock_vectors){
  const int64_t got=clk::offset_seconds(clk::zones[v.zone],v.utc);
  if(got!=v.offset){fprintf(stderr,"%s at %lld: got %lld expected %d\n",clk::zones[v.zone].name,(long long)v.utc,(long long)got,v.offset);abort();}
  ++checks;++n;
 }
 // a clock kept in local time (as Windows does) gives back the same UTC, away from the changes
 for(unsigned z=0;z<clk::zone_count;++z)for(int64_t t=utc(2025,1,1,0);t<utc(2027,1,1,0);t+=86400*7+3600*5+17){
  const int64_t back=clk::from_local(clk::zones[z],clk::to_local(clk::zones[z],t));
  if(back!=t){const clk::Civil c=clk::civil(clk::to_local(clk::zones[z],t));CHECK(c.hour<=3);}   // only the ambiguous hour may differ
  else ++checks;
 }
 // text
 { clk::Civil c{};c.hour=0;c.minute=0;CHECK(std::string(clk::time_text(c,false).s)=="12:00 AM");c.hour=12;CHECK(std::string(clk::time_text(c,false).s)=="12:00 PM");
   c.hour=9;c.minute=7;c.second=3;CHECK(std::string(clk::time_text(c,true,true).s)=="09:07:03");
   const clk::Civil d=clk::civil(utc(2026,11,21,12));CHECK(std::string(clk::long_date(d).s)=="Saturday, November 21, 2026");}
 for(unsigned z=0;z<clk::zone_count;++z)CHECK(clk::zones[z].name[0]&&clk::zones[z].std_abbr[0]);
 printf("Clock tests passed: %u checks (%u from the IANA time zone database)\n",checks,n);
}
