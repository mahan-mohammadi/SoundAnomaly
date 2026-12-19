#pragma once
#include <string>
#define WIFI_AP 1
struct WiFiMock {void mode(int){} bool softAP(const char*,const char*){return true;} void softAPdisconnect(bool){} struct IP{std::string toString(){return "192.168.4.1";}}; IP softAPIP(){return {};}};inline WiFiMock WiFi;
