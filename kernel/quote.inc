// Quote of the day (0.56.2). Double-click the desktop logo: MOKI asks the Dell (the pantry server,
// http://192.168.1.217:8080/quote.txt) for today's quote and shows the words in a box. The Dell does the
// https:// part, which MOKI cannot do on the laptop. Uses the same single connection as the Browser and
// printing, so it waits if either is busy.
const char* const quote_url="http://192.168.1.217:8080/quote.txt";
uint8_t quote_buffer[4096];
struct QuoteState{bool loading=false;uint32_t started=0;};
QuoteState quote_state{};
void quote_start(){
 if(quote_state.loading)return;
 if(web_loading()||print_busy()){show_dialog("Quote of the Day","The network is busy right now. Double-click the logo again in a moment.");return;}
 if(!net::has_address()){show_dialog("Quote of the Day","MOKI has no network yet. Check that Wi-Fi is connected, then try again.");return;}
 net::Url u;ip_addr_t to;
 if(!net::parse_url(quote_url,u)||!net::parse_ip(u.host,to)||!net::http_start(to,u,quote_buffer,sizeof quote_buffer)){
  show_dialog("Quote of the Day","MOKI could not start the request.");return;
 }
 quote_state.loading=true;quote_state.started=sys_now();
 show_dialog("Quote of the Day","Getting today's quote from the Dell...");
}
void quote_tick(){
 if(!quote_state.loading)return;
 if(net::http.failed){
  quote_state.loading=false;
  show_dialog("Quote of the Day","The Dell did not answer. Is the Dell on, and is the pantry running?");return;
 }
 if(!net::http.done){
  if(sys_now()-quote_state.started>10000){net::http_cancel();quote_state.loading=false;show_dialog("Quote of the Day","The Dell took too long to answer.");}
  return;
 }
 quote_state.loading=false;
 net::Reply r;
 if(!net::parse_reply(quote_buffer,net::http.len,r)||r.status!=200||!r.body_len){
  show_dialog("Quote of the Day","The Dell answered, but not with a quote. Update the pantry on the Dell to the newest version.");return;
 }
 static char text[480];unsigned n=0;
 for(uint32_t i=0;i<r.body_len&&n+1<sizeof text;++i){
  const char c=char(quote_buffer[r.body+i]);
  if(c=='\r')continue;
  text[n++]=(c=='\n'||(c>=32&&c<127))?c:'?';
 }
 text[n]=0;
 show_dialog("Quote of the Day",text);
}
