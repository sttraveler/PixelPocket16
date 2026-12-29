#pragma once
#include <stddef.h>
#include <string.h>

// Keep network credentials out of logs and out of the source code.
namespace provisioning {
struct Credentials {
  char ssid[33];
  char password[65];
  char city[81];
};
inline int hexValue(char c) {
  if (c >= '0' && c <= '9') return c-'0';
  if (c >= 'a' && c <= 'f') return c-'a'+10;
  if (c >= 'A' && c <= 'F') return c-'A'+10;
  return -1;
}
inline bool decodeField(const char* src, size_t len, char* dst, size_t cap) {
  size_t n=0;
  for (size_t i=0; i<len; i++) {
    char c=src[i];
    if (c=='+') c=' ';
    else if (c=='%') {
      if (i+2>=len) return false;
      int a=hexValue(src[i+1]), b=hexValue(src[i+2]);
      if (a<0 || b<0) return false;
      c=char((a<<4)|b);
      i+=2;
    }
    if (!c || c=='\r' || c=='\n' || n+1>=cap) return false;
    dst[n++]=c;
  }
  dst[n]=0;
  return true;
}
inline bool parseForm(const char* data,size_t n,Credentials& out) {
  Credentials tmp{};
  bool ssid=false,manual=false,pass=false,city=false;
  char typed[33]={};
  for (size_t i=0; i<n;) {
    size_t j=i;
    while (j<n && data[j]!='&') ++j;
    if (j-i<2 || data[i+1]!='=') return false;
    if (data[i]=='s' && !ssid) {
      if (!decodeField(data+i+2,j-i-2,tmp.ssid,sizeof tmp.ssid)) return false;
      ssid=true;
    } else if (data[i]=='m' && !manual) {
      if (!decodeField(data+i+2,j-i-2,typed,sizeof typed)) return false;
      manual=true;
    } else if (data[i]=='c' && !city) {
      if (!decodeField(data+i+2,j-i-2,tmp.city,sizeof tmp.city)) return false;
      city=true;
    } else if (data[i]=='p' && !pass) {
      if (!decodeField(data+i+2,j-i-2,tmp.password,sizeof tmp.password)) return false;
      pass=true;
    } else return false;
    i=j+1;
  }
  // Do not trim SSIDs or passwords: spaces can be significant.
  if (typed[0]) memcpy(tmp.ssid,typed,sizeof typed);
  size_t begin=0,end=strlen(tmp.city);
  while (begin<end && tmp.city[begin]==' ') ++begin;
  while (end>begin && tmp.city[end-1]==' ') --end;
  if (!city || end==begin) return false;
  memmove(tmp.city,tmp.city+begin,end-begin);
  tmp.city[end-begin]=0;
  size_t k=strlen(tmp.password);
  if (!tmp.ssid[0] || !pass || (k>0 && k<8)) return false;
  if (k==64) for (size_t i=0;i<k;i++) if (hexValue(tmp.password[i])<0) return false;
  out=tmp;
  return true;
}
}
