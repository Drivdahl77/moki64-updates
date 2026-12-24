#pragma once
// Time zones, daylight saving and clock text for the desktop (0.18.0).
// The PC's clock (CMOS RTC) is read as UTC seconds since 1970; this turns it into local time.
// Freestanding: no library calls, no floating point.
#include <stdint.h>

namespace clk {

enum Rule:uint8_t{NO_DST,US_DST,EU_DST,AU_DST,NZ_DST};
struct Zone{const char* name;int16_t offset;uint8_t rule;const char* std_abbr;const char* dst_abbr;};
// offset: minutes east of UTC outside daylight saving.
constexpr Zone zones[]={
 {"UTC (no daylight saving)",0,NO_DST,"UTC","UTC"},
 {"US Hawaii",-600,NO_DST,"HST","HST"},
 {"US Alaska",-540,US_DST,"AKST","AKDT"},
 {"US Pacific (Los Angeles)",-480,US_DST,"PST","PDT"},
 {"US Mountain (Denver)",-420,US_DST,"MST","MDT"},
 {"US Arizona (Phoenix)",-420,NO_DST,"MST","MST"},
 {"US Central (Chicago)",-360,US_DST,"CST","CDT"},
 {"US Eastern (New York)",-300,US_DST,"EST","EDT"},
 {"Canada Atlantic (Halifax)",-240,US_DST,"AST","ADT"},
 {"Canada Newfoundland",-210,US_DST,"NST","NDT"},
 {"Mexico City",-360,NO_DST,"CST","CST"},
 {"Brazil (Sao Paulo)",-180,NO_DST,"BRT","BRT"},
 {"UK and Ireland (London)",0,EU_DST,"GMT","BST"},
 {"Central Europe (Paris, Berlin)",60,EU_DST,"CET","CEST"},
 {"Eastern Europe (Athens, Kyiv)",120,EU_DST,"EET","EEST"},
 {"Moscow",180,NO_DST,"MSK","MSK"},
 {"Gulf (Dubai)",240,NO_DST,"GST","GST"},
 {"India",330,NO_DST,"IST","IST"},
 {"China, Singapore, Perth",480,NO_DST,"CST","CST"},
 {"Japan and Korea",540,NO_DST,"JST","JST"},
 {"Australia East (Sydney)",600,AU_DST,"AEST","AEDT"},
 {"Australia Queensland (Brisbane)",600,NO_DST,"AEST","AEST"},
 {"New Zealand (Auckland)",720,NZ_DST,"NZST","NZDT"},
};
constexpr unsigned zone_count=sizeof zones/sizeof zones[0];
constexpr unsigned default_zone=4;               // US Mountain

// ---- calendar (proleptic Gregorian) ---------------------------------------------------
inline bool leap(int64_t y){return (y%4==0&&y%100!=0)||y%400==0;}
inline unsigned month_days(int64_t y,unsigned m){static const uint8_t d[12]={31,28,31,30,31,30,31,31,30,31,30,31};return d[m-1]+(m==2&&leap(y));}
// Days since 1970-01-01 (H. Hinnant's algorithm).
inline int64_t days_from_civil(int64_t y,unsigned m,unsigned d){
 y-=m<=2;const int64_t era=(y>=0?y:y-399)/400;const unsigned yoe=unsigned(y-era*400);
 const unsigned doy=(153*(m+(m>2?-3:9))+2)/5+d-1;const unsigned doe=yoe*365+yoe/4-yoe/100+doy;
 return era*146097+int64_t(doe)-719468;
}
struct Civil{int64_t year;unsigned month,day,hour,minute,second,weekday;};   // weekday 0 = Sunday
inline Civil civil(int64_t t){
 int64_t days=t/86400,rem=t%86400;if(rem<0){rem+=86400;--days;}
 Civil c{};c.hour=unsigned(rem/3600);c.minute=unsigned(rem/60%60);c.second=unsigned(rem%60);
 c.weekday=unsigned(((days%7)+11)%7);                     // 1970-01-01 was a Thursday
 const int64_t z=days+719468;const int64_t era=(z>=0?z:z-146096)/146097;const unsigned doe=unsigned(z-era*146097);
 const unsigned yoe=(doe-doe/1460+doe/36524-doe/146096)/365;const int64_t y=int64_t(yoe)+era*400;
 const unsigned doy=doe-(365*yoe+yoe/4-yoe/100);const unsigned mp=(5*doy+2)/153;
 c.day=doy-(153*mp+2)/5+1;c.month=mp<10?mp+3:mp-9;c.year=y+(c.month<=2);
 return c;
}
// Day of the month of the n-th Sunday (n = 1..4), or the last Sunday (n = 0).
inline unsigned sunday(int64_t y,unsigned m,unsigned n){
 if(!n){const unsigned last=month_days(y,m);const unsigned wd=unsigned(((days_from_civil(y,m,last)%7)+11)%7);return last-wd;}
 const unsigned wd=unsigned(((days_from_civil(y,m,1)%7)+11)%7);
 return 1+(7-wd)%7+7*(n-1);
}
inline int64_t at(int64_t y,unsigned m,unsigned d,unsigned h){return days_from_civil(y,m,d)*86400+int64_t(h)*3600;}

// Is daylight saving in force at UTC time t?
inline bool dst(const Zone& z,int64_t t){
 if(z.rule==NO_DST)return false;
 const int64_t std=int64_t(z.offset)*60;
 const int64_t y=civil(t+std).year;
 switch(z.rule){
  case US_DST:{   // 2:00 local standard time, second Sunday of March, to 2:00 local daylight time, first Sunday of November
   const int64_t on=at(y,3,sunday(y,3,2),2)-std,off=at(y,11,sunday(y,11,1),2)-std-3600;
   return t>=on&&t<off;}
  case EU_DST:{   // 1:00 UTC, last Sunday of March to last Sunday of October
   const int64_t on=at(y,3,sunday(y,3,0),1),off=at(y,10,sunday(y,10,0),1);
   return t>=on&&t<off;}
  case AU_DST:{   // 2:00 standard, first Sunday of October, to 3:00 daylight (2:00 standard), first Sunday of April
   const int64_t off=at(y,4,sunday(y,4,1),2)-std,on=at(y,10,sunday(y,10,1),2)-std;
   return t<off||t>=on;}
  case NZ_DST:{   // 2:00 standard, last Sunday of September, to 3:00 daylight, first Sunday of April
   const int64_t off=at(y,4,sunday(y,4,1),2)-std,on=at(y,9,sunday(y,9,0),2)-std;
   return t<off||t>=on;}
 }
 return false;
}
inline int64_t offset_seconds(const Zone& z,int64_t utc){return int64_t(z.offset)*60+(dst(z,utc)?3600:0);}
inline int64_t to_local(const Zone& z,int64_t utc){return utc+offset_seconds(z,utc);}
// The PC's clock set to local time (as Windows does): its reading is local, so find UTC.
inline int64_t from_local(const Zone& z,int64_t local){
 const int64_t guess=local-int64_t(z.offset)*60;        // standard time first
 return dst(z,guess-3600)?guess-3600:guess;
}
inline const char* abbreviation(const Zone& z,int64_t utc){return dst(z,utc)?z.dst_abbr:z.std_abbr;}

// ---- text ----------------------------------------------------------------------------------
constexpr const char* day_short[7]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
constexpr const char* day_long[7]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
constexpr const char* month_short[12]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
constexpr const char* month_long[12]={"January","February","March","April","May","June","July","August","September","October","November","December"};
struct Text{char s[64];unsigned n=0;
 void add(const char* p){while(*p&&n<63)s[n++]=*p++;s[n]=0;}
 void num(uint64_t v,unsigned width=1){char b[24];unsigned k=0;do{b[k++]=char('0'+v%10);v/=10;}while(v);while(k<width)b[k++]='0';while(k&&n<63)s[n++]=b[--k];s[n]=0;}
};
// "2:05 PM" or "14:05".
inline Text time_text(const Civil& c,bool h24,bool seconds=false){
 Text t;
 if(h24){t.num(c.hour,2);}else{const unsigned h=c.hour%12;t.num(h?h:12);}
 t.add(":");t.num(c.minute,2);
 if(seconds){t.add(":");t.num(c.second,2);}
 if(!h24)t.add(c.hour<12?" AM":" PM");
 return t;
}
// "Sat Nov 21"
inline Text short_date(const Civil& c){Text t;t.add(day_short[c.weekday]);t.add(" ");t.add(month_short[c.month-1]);t.add(" ");t.num(c.day);return t;}
// "Saturday, November 21, 2026"
inline Text long_date(const Civil& c){Text t;t.add(day_long[c.weekday]);t.add(", ");t.add(month_long[c.month-1]);t.add(" ");t.num(c.day);t.add(", ");t.num(uint64_t(c.year));return t;}

}  // namespace clk
