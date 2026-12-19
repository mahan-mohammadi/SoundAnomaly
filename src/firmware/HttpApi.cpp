#include "State.h"
#include "HttpApi.h"

namespace soundanomaly {

WebServer server(80);
// Bounded JSON formatting; snapshot is copied under lock, then served outside it.
void appendJson(char *buf,size_t cap,size_t &used,const char *fmt,...) {
  if(cap==0||used>=cap-1) return;
  va_list ap; va_start(ap,fmt); int n=vsnprintf(buf+used,cap-used,fmt,ap); va_end(ap);
  if(n<0){used=cap-1;buf[used]=0;return;}
  used+=std::min(size_t(n),cap-used-1);
}

} // namespace soundanomaly
