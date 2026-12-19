#include "State.h"
#include "HttpApi.h"
#include "Snapshot.h"
#include "../../LongHistory.h"

namespace soundanomaly {
void serveCSV() {
  Snapshot s;
  copySnapshot(s);
  char buf[4096];size_t used=0;buf[0]=0;
  appendJson(buf,sizeof(buf),used,"event_id,boot_id,start_uptime_ms,duration_ms,peak_score,nearest_profile,cluster,interrupted,current_cluster_label\r\n");
  for(int i=s.eventCount-1;i>=0;--i) {
    const Event &e=s.recent[i];if(s.alarmActive&&e.id==s.events) continue;
    appendJson(buf,sizeof(buf),used,"%lu,%lu,%lu,%lu,%.3f,%d,%d,%d,%s\r\n",(unsigned long)e.id,(unsigned long)e.boot,(unsigned long)e.startMs,(unsigned long)e.durationMs,e.peak,e.profile+1,e.cluster,int(e.interrupted),e.cluster>0&&e.cluster<=s.clusterCount?s.clusterMeta[e.cluster-1].label:"");
  }
  server.sendHeader("Cache-Control","no-store");if(used>=sizeof(buf)-1){server.send(500,"text/plain","Event CSV capacity exceeded");return;}
  server.sendHeader("Content-Disposition","attachment; filename=sound-events.csv");
  server.send(200,"text/csv",buf);
}
// Copy once under the same lock as completed-window publication, then format outside it.
void serveConditionCSV(){
  ConditionWindow rows[CONDITION_HISTORY];int count;
  portENTER_CRITICAL(&snapshotMux);count=conditionCount;
  for(int i=0;i<count;++i)rows[i]=conditionHistory[(conditionHead+CONDITION_HISTORY-count+i)%CONDITION_HISTORY];
  portEXIT_CRITICAL(&snapshotMux);
  char buf[8192];size_t used=0;buf[0]=0;
  appendJson(buf,sizeof(buf),used,"boot_id,end_uptime_ms,profile,profile_window,mean_baseline_capped,peak_baseline_capped,relative_level_delta_db,alarm_frame_pct,fast_ema,slow_ema,alarm_threshold\r\n");
  for(int i=0;i<count;++i){const auto &w=rows[i];appendJson(buf,sizeof(buf),used,"%lu,%lu,%d,%lu,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.2f\r\n",(unsigned long)bootId,(unsigned long)w.endMs,w.profile+1,(unsigned long)w.index,w.mean,w.peak,w.levelDelta,w.alarmPct,w.fast,w.slow,w.threshold);}
  server.sendHeader("Cache-Control","no-store");if(used>=sizeof(buf)-1){server.send(500,"text/plain","Condition CSV capacity exceeded");return;}
  server.sendHeader("Content-Disposition","attachment; filename=sound-condition.csv");server.send(200,"text/csv",buf);
}
// Shared snapshot copied once; no formatting or flash calls under the lock.
void serveLongHistory(bool csv){
  LongStore copy;bool dirty,error;int slot;
  portENTER_CRITICAL(&snapshotMux);copy=longStore;dirty=longDirty;error=longError;slot=longSlot;portEXIT_CRITICAL(&snapshotMux);
  char buf[8192];size_t used=0;buf[0]=0;
  if(csv)appendJson(buf,sizeof(buf),used,"observation_minutes,profile,end_boot_id,end_uptime_ms,mean_baseline_capped,peak_baseline_capped,relative_level_delta_db\r\n");
  else {
    appendJson(buf,sizeof(buf),used,"{\"boot\":%lu,\"generation\":%lu,\"saved\":%d,\"dirty\":%d,\"error\":%d,\"partial\":[",(unsigned long)bootId,(unsigned long)copy.generation,slot>=0,dirty,error);
    for(int i=0;i<MAX_PROFILES;++i)appendJson(buf,sizeof(buf),used,"%s[%lu,%lu]",i?",":"",(unsigned long)copy.hour[i].minutes,(unsigned long)copy.day[i].minutes);
    appendJson(buf,sizeof(buf),used,"],\"hours\":[");
  }
  for(int kind=0;kind<2;++kind){
    const uint32_t count=kind?copy.dayCount:copy.hourCount,head=kind?copy.dayHead:copy.hourHead,cap=kind?LONG_DAYS:LONG_HOURS;
    const LongRecord *rows=kind?copy.days:copy.hours;
    if(kind&&!csv)appendJson(buf,sizeof(buf),used,"],\"days\":[");
    for(uint32_t i=0;i<count;++i){const auto &r=rows[(head+cap-count+i)%cap];
      if(csv)appendJson(buf,sizeof(buf),used,"%d,%d,%lu,%lu,%.3f,%.3f,%.3f\r\n",kind?1440:60,r.profile+1,(unsigned long)r.boot,(unsigned long)r.endMs,r.mean,r.peak,r.level);
      else appendJson(buf,sizeof(buf),used,"%s[%d,%lu,%lu,%.3f,%.3f,%.3f]",i?",":"",r.profile+1,(unsigned long)r.boot,(unsigned long)r.endMs,r.mean,r.peak,r.level);
    }
  }
  if(!csv)appendJson(buf,sizeof(buf),used,"]}");
  server.sendHeader("Cache-Control","no-store");if(used>=sizeof(buf)-1){server.send(500,"text/plain","Long history capacity exceeded");return;}
  if(csv)server.sendHeader("Content-Disposition","attachment; filename=sound-long-history.csv");
  server.send(200,csv?"text/csv":"application/json",buf);
}
void serveEvaluationCSV(){
  Evaluation e;portENTER_CRITICAL(&snapshotMux);e=evaluation;portEXIT_CRITICAL(&snapshotMux);
  char buf[4096];size_t used=0;buf[0]=0;
  appendJson(buf,sizeof(buf),used,"boot_id,trial,label,start_uptime_ms,frames,alarm_frames,first_alarm_hop,peak_score,threshold\n");
  for(unsigned i=0;i<e.count;++i){const auto &r=e.rows[i];char first[16]={};if(r.first!=UINT32_MAX)snprintf(first,sizeof(first),"%lu",(unsigned long)r.first);
    appendJson(buf,sizeof(buf),used,"%lu,%u,%s,%lu,%lu,%lu,%s,%.4f,%.2f\n",(unsigned long)bootId,i+1,r.label==1?"normal":"abnormal",(unsigned long)r.startMs,(unsigned long)r.frames,(unsigned long)r.alarms,first,r.peak,e.threshold);}
  server.sendHeader("Cache-Control","no-store");if(used>=sizeof(buf)-1){server.send(500,"text/plain","Evaluation CSV capacity exceeded");return;}server.sendHeader("Content-Disposition","attachment; filename=evaluation.csv");server.send(200,"text/csv",buf);
}

} // namespace soundanomaly
