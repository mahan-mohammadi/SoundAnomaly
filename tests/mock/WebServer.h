#pragma once
#include <string>
#include <map>
#define HTTP_GET 0
#define HTTP_POST 1
class WebServer {public:std::string response; int status=0; std::map<std::string,std::string> args;WebServer(int){} template<class T> void on(const char*,int,T){} void begin(){} void handleClient(){} void sendHeader(const char*,const char*){} void send(int a,const char*,const char*x){status=a;response=x;}void send_P(int a,const char*b,const char*c){send(a,b,c);} bool hasArg(const char*k){return args.count(k);}std::string arg(const char*k){return hasArg(k)?args[k]:std::string{};}};
