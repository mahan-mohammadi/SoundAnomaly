#include "State.h"
#include "HttpApi.h"
#include "Network.h"
#include "../../DashboardPage.h"
 
namespace soundanomaly {
 
static const char AP_PASSWORD_TEMP[]="sound1234";   // TEMPORARY fixed Wi-Fi password (8-63 characters)
 
void dashboardTask(void *) {
  server.on("/evaluation.csv",HTTP_GET,serveEvaluationCSV);
  server.on("/api/profiles",HTTP_GET,serveProfiles);server.on("/api/profile-backup",HTTP_GET,serveBackup);server.on("/api/profile",HTTP_POST,serveProfileEdit);
  server.on("/",HTTP_GET,[]{server.send_P(200,"text/html",PAGE);});
  server.on("/events.csv",HTTP_GET,serveCSV); server.on("/condition.csv",HTTP_GET,serveConditionCSV); server.on("/api/long-history",HTTP_GET,[]{serveLongHistory(false);}); server.on("/long-history.csv",HTTP_GET,[]{serveLongHistory(true);}); server.on("/api/status",HTTP_GET,serveStatus); server.on("/api/control",HTTP_POST,serveControl); server.on("/api/sensitivity",HTTP_POST,serveSensitivity); server.on("/api/cluster",HTTP_POST,serveLabel); server.begin();
  for(;;) {server.handleClient();vTaskDelay(pdMS_TO_TICKS(5)+1);}
}
void startDashboard() {
  if(!ENABLE_DASHBOARD) return;
  // TEMPORARY fixed Wi-Fi password for bench testing; restore the random one before field use.
  // The access point does not join any existing network.
  const char *password=AP_PASSWORD_TEMP;
  snprintf(controlToken,sizeof(controlToken),"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());
  WiFi.mode(WIFI_AP);
  if(!WiFi.softAP("SoundAnomaly-V29",password)) {Serial.printf("# Wi-Fi AP failed; Serial still works\n");return;}
  if(xTaskCreatePinnedToCore(dashboardTask,"sound-web",20480,nullptr,1,nullptr,0)!=pdPASS) {
    Serial.printf("# Dashboard task failed; Serial still works\n"); WiFi.softAPdisconnect(true); return;
  }
  Serial.printf("# Wi-Fi: SoundAnomaly-V29 | Password: %s (temporary fixed) | http://%s\n",password,WiFi.softAPIP().toString().c_str());
}
 
} // namespace soundanomaly
 