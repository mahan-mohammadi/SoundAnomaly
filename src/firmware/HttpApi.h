#pragma once
#include "Types.h"
#include <stddef.h>
#include <WebServer.h>

namespace soundanomaly {
void appendJson(char *buf,size_t cap,size_t &used,const char *fmt,...) __attribute__((format(printf,4,5)));
void serveStatus();
void serveCSV();
void serveConditionCSV();
void serveLongHistory(bool csv);
void serveEvaluationCSV();
void serveControl();
void serveSensitivity();
bool parseU32(const char *p,uint32_t &out);
void serveLabel();
void serveProfiles();
void serveBackup();
void serveProfileEdit();
extern WebServer server;
constexpr size_t STATUS_JSON_CAP=10240;

} // namespace soundanomaly
