#pragma once
#include <map>
#include <vector>
#include <string>
#include <cstring>
inline std::map<std::string,std::vector<unsigned char>> mockNvs;
inline bool failProfiles=false,failArchive=false,failScales=false,failLong=false,failNames=false,failLongRemove=false;
class Preferences {public:bool begin(const char*,bool,const char*){return true;}void end(){} bool isKey(const char*k){return mockNvs.count(k);} bool remove(const char*k){if(failLongRemove&&std::string(k).find("trend16")==0)return false;return mockNvs.erase(k)>0;} size_t getBytesLength(const char*k){return isKey(k)?mockNvs[k].size():0;} size_t getBytes(const char*k,void*p,size_t n){if(getBytesLength(k)!=n)return 0;memcpy(p,mockNvs[k].data(),n);return n;} size_t putBytes(const char*k,const void*p,size_t n){if((failNames&&std::string(k)=="names17")||(failLong&&std::string(k).find("trend16")==0)||(failScales&&std::string(k)=="scales12")||(failProfiles&&std::string(k)=="profiles")||(failArchive&&std::string(k)=="events"))return 0;auto b=(const unsigned char*)p;mockNvs[k]={b,b+n};return n;}};
