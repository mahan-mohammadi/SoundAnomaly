"""Optional browser smoke tests using Chromium and Python Playwright, with mock telemetry.
Run: python tests/browser_test.py [preview_png_path]
No ESP32, network or actual recordings needed. Requires playwright and Chromium.
"""
from pathlib import Path
import re, json, math, sys, shutil
from playwright.sync_api import sync_playwright
root=Path(__file__).resolve().parents[1]
html=(root/'web/dashboard.html').read_text(encoding='utf-8')
state=dict(boot=123456,score=1.28,smooth=1.12,threshold=4.5,level=36.4,profile=1,profiles=2,progress=100,events=7,errors=0,alarm=0,clip=0,collecting=0,fitting=0,paused=0,valid=1,bands=[-60,-30,-7,-13,-22,-36,-49,-65],heat=[-60+45*math.exp(-((i-7)/3)**2)+20*math.exp(-((i-17)/2)**2) for i in range(32)],staticScore=1.28,temporalScore=.65,temporalReady=1,overflows=0,history=[dict(id=7,start=168300,duration=1280,peak=7.6,profile=1,boot=123456,cluster=1,interrupted=0),dict(id=6,start=122400,duration=540,peak=5.8,profile=2,boot=123456,cluster=2,interrupted=0)],clusters=[4,3],predictionScore=.82,predictionReady=1,calibration=1.12,frameUs=3210,peakFrameUs=5600,slowFrames=0,totalFrameUs=3400,peakTotalFrameUs=6200,slowTotalFrames=0,recurrentScore=.95,recurrentReady=1,driftScore=.42,driftReady=1,ageMs=12,stale=0,freeInternal=188000,largestInternal=110000,freeExternal=6814000,trainingExternal=1,adcDC=2042,adcRms=66.2,adcClipPct=0,clippedFrames=0,readTimeouts=0,profileSwitches=1,modelSaveError=0,archiveSaveError=0,trainGoal=3750,trainAccepted=3750,trainCapacity=18750,fitPercent=100,fitPhase=0,trainQuiet=120,trainRejected=4,trainGaps=5,invalidFrames=0,splitQuiet=[80,20,20],dirty=0,storageError=0,commandSequence=0,commandResult=0,token='demo-token')
state['reliability']=dict(running=1,retryPending=0,failures=2,recoveries=1,attempts=1,starts=2,timeoutStreak=0,lastStage=9,lastError=0,lastFaultMs=60000,minInternal=170000,minLargest=95000,loopStack=3600,webStack=7200,resetReason=1)
state['spectral']=dict(ready=1,fluxReady=1,dominantHz=1000,centroidHz=1250,bandwidthHz=430,rolloffHz=1800,entropy=.37,flux=.11,shares=[.12,.73,.11,.04])
state['effects']=dict(ready=1,toneReady=1,shiftReady=1,repeatReady=1,levelReady=1,modulationReady=1,toneHz=1012.5,concentration=.86,shiftHz=-6.4,shiftRate=-50,levelChangeDb=.2,crest=1.6,modulation=1.4,repetition=.78)
state['harmonic']=dict(ready=1,deviationReady=1,stabilityReady=1,count=4,fundamentalHz=500,coverage=.9,bandRatioDb=9.5424,deviationPct=.23,stabilityPct=.12,shares=[.20,.45,.15,.10,0,0],changeReady=1,dominantOrder=2,overtonePct=77.7778,centroidOrder=2.1667,changePct=12.5,detunePct=[0,.25,-.2,0,0,0])
state["pattern"]=dict(ready=1,kind=2,candidate=2,streak=4)
state.update(adaptState=8,baselineScore=1.48,workingScore=1.28,modelHealth=[dict(updates=142,rejected=0,rollbacks=0,movement=.0078,anchorMean=.42,locked=0),dict(updates=37,rejected=1,rollbacks=1,movement=0,anchorMean=.38,locked=1)])
state.update(scaleSaveError=0,scales=[dict(enabled=1,ready=1,ratio=.42,progress=37,fitBlocks=312,calBlocks=78),dict(enabled=1,ready=1,ratio=.73,progress=56,fitBlocks=78,calBlocks=19),dict(enabled=1,ready=1,ratio=1.18,progress=22,fitBlocks=19,calBlocks=4)])
state.update(clusterMeta=[dict(label='Fan rattle',frozen=1,separation=2.3),dict(label='',frozen=0,separation=2.3)],archiveRevision=0,labelSequence=0,labelResult=0)
state.update(perf=dict(count=100,featureUs=1200,analysisUs=1800,outputUs=400,meanUs=3000,p95Bin=5,bins=[0,5,20,45,27,0,0,0,0,0,0,0,0,0,0,0,3]))
state.update(conditionProfile=1,conditionFrames=1500,conditionHistoryCount=10,condition=[dict(windows=8,discarded=2,lastMs=480000,mean=2.3,peak=5.1,levelDelta=1.2,alarmPct=3.0,fast=2.1,slow=1.5,threshold=4.5),dict(windows=2,discarded=1,lastMs=600000,mean=.7,peak=1.2,levelDelta=-.6,alarmPct=0,fast=.8,slow=.75,threshold=4.5)])
state['evaluation']=dict(label=0,frames=0,count=6,aborted=1,threshold=4.5,invalidated=0,totals=[dict(trials=3,frames=3000,alarms=30,detected=1,latencyHops=50,bins=[1800,1000,150,30,10,5,3,1,1]),dict(trials=3,frames=3000,alarms=2400,detected=2,latencyHops=25,bins=[100,200,300,600,700,400,300,200,200])])
long_state=dict(boot=123456,generation=12,saved=1,dirty=0,error=0,partial=[[24,804],[12,72],[0,0],[0,0]],hours=[[1,123456,i*3600000,1.1+i*.11,3.8+i*.19,-.4+i*.1] for i in range(1,13)]+[[2,123456,46800000,.7,1.3,-.6]],days=[[1,123455,86400000,1.2,4.1,.2],[1,123456,86400000,1.8,5.6,.7]])
profile_state=dict(boot=123456,revision=1,sequence=0,result=0,error=0,profiles=[dict(name='Fan low speed',hash=123456789),dict(name='Fan high speed',hash=987654321)])
# Mock browser fetch directly, avoiding network navigation and external services.
mock_fetch = """() => {
 window.mockCommands=[]; window.mockSens=[]; window.mockOffline=false;
 window.fetch=async (path,options={})=>{
  if(window.mockOffline)throw Error('offline');
  if(path==='/api/long-history')return new Response(JSON.stringify({...window.mockLong,boot:window.mockState.boot}),{status:200});
  if(path==='/api/profiles')return new Response(JSON.stringify({...window.mockProfiles,boot:window.mockState.boot}),{status:200});
  if(path==='/api/profile'){const a=options.body,d=window.mockProfiles;d.sequence++;if(+a.get('revision')!==d.revision){d.result=4;return new Response('Queued',{status:202});}if(window.mockProfileFail){d.result=3;return new Response('Queued',{status:202});}if(a.get('op')==='rename')d.profiles[+a.get('id')-1].name=a.get('name');else if(['delete','replace'].includes(a.get('op'))){const i=+a.get('id')-1;window.mockHistoryPolicy=a.get('confirm');if(!['KEEP_OTHER_HISTORY','RESET_HISTORY'].includes(a.get('confirm'))||+a.get('hash')!==d.profiles[i].hash||!window.mockState.paused){d.result=2;return new Response('Queued',{status:202});}if(a.get('op')==='delete')d.profiles.splice(i,1);else d.profiles[i]={name:'Replacement',hash:777};}else d.profiles.push({name:'Imported',hash:555});d.result=1;d.revision++;return new Response('Queued',{status:202});}
  if(path==='/api/status')return new Response(JSON.stringify(window.mockState),{status:200});
  if(path==='/api/cluster'){
   const a=options.body,s=window.mockState;if(a.get('token')!=='demo-token')return new Response('Invalid token',{status:403});
   s.labelSequence++;if(+a.get('revision')!==s.archiveRevision){s.labelResult=4;return new Response('Queued',{status:202});}
   if(window.mockLabelFail){s.labelResult=3;return new Response('Queued',{status:202});}
   const i=+a.get('id')-1;s.clusterMeta[i].label=a.get('label');s.clusterMeta[i].frozen=+a.get('frozen');s.archiveRevision++;s.labelResult=1;return new Response('Queued',{status:202});
  }
  if(path==='/api/control'){
   const args=options.body,c=args.get('cmd'); if(args.get('token')!=='demo-token')return new Response('Invalid token',{status:403});
   window.mockCommands.push(c);const s=window.mockState;s.commandSequence++;s.commandResult=1;
   if(c==='z'){s.evaluation={label:0,frames:0,count:0,aborted:0,threshold:0,invalidated:0,totals:[0,1].map(()=>({trials:0,frames:0,alarms:0,detected:0,latencyHops:0,bins:Array(9).fill(0)}))};}
   if(c==='u'||c==='v'){s.evaluation.label=c==='u'?1:2;s.evaluation.frames=125;s.evaluation.threshold=s.threshold;}
   if(c==='y'){const e=s.evaluation,t=e.totals[e.label-1];t.trials++;t.frames+=e.frames;t.bins[0]+=e.frames;e.count++;e.label=0;e.frames=0;}
   if(c==='b'){s.paused=1;s.adaptState=1;s.modelHealth.forEach(m=>{m.locked=0;m.movement=0;m.rollbacks++;});}
   if('1250'.includes(c))Object.assign(s,{collecting:1,valid:0,trainGoal:{'1':1200,'2':3750,'5':9375,'0':18750}[c],trainAccepted:0,progress:0,fitPercent:0,trainQuiet:0,trainRejected:0,trainGaps:0,splitQuiet:[0,0,0]});
   return new Response('Queued',{status:202});
  }
  if(path==='/api/sensitivity'){
   const a=options.body,s=window.mockState,t=+a.get('tenths');if(a.get('token')!=='demo-token')return new Response('Invalid token',{status:403});
   if(!Number.isInteger(t)||t<20||t>120)return new Response('Invalid sensitivity',{status:400});
   window.mockSens.push(t);s.commandSequence++;s.commandResult=1;s.threshold=t/10;return new Response('Queued',{status:202});
  }
  throw Error('Unexpected request');
 };
}"""

with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=shutil.which('chromium') or None,headless=True,args=['--no-sandbox'])
    page=browser.new_page(viewport={'width':1440,'height':1000},device_scale_factor=1)
    errors=[];page.on('pageerror',lambda e: errors.append(str(e)));page.on('dialog',lambda d:d.accept())
    page.evaluate(mock_fetch);page.evaluate('(s)=>window.mockState=s',state);page.evaluate('(s)=>window.mockLong=s',long_state);page.evaluate('(s)=>window.mockProfiles=s',profile_state);page.set_content(html);page.wait_for_function("document.querySelector('#state').textContent==='Monitoring · advisory'")
    assert page.title()=="Sound Anomaly · V29" and page.locator(".version").inner_text()=="/ V29"
    assert page.locator('#harmonicF0').inner_text()=='500.0 Hz' and page.locator('#harmonicShare1').inner_text()=='45.0%'
    assert page.locator('#harmonicDominant').inner_text()=='H2' and page.locator('#harmonicOvertone').inner_text()=='77.8%' and page.locator('#harmonicChange').inner_text()=='12.5%'
    assert page.locator('#harmonicDetune1').inner_text()=='+0.25%' and page.locator('#harmonicDetune4').inner_text()=='—'
    assert page.evaluate("!('history' in historySample(latest)) && !('token' in historySample(latest)) && historySample(latest).heat.length===32")
    page.evaluate('window.mockState.harmonic.changeReady=0');page.wait_for_function("document.querySelector('#harmonicChange').textContent==='—'")
    page.evaluate('window.mockState.harmonic.changeReady=1');page.wait_for_function("document.querySelector('#harmonicChange').textContent==='12.5%'")
    page.evaluate('window.mockState.harmonic.stabilityReady=0;window.mockState.harmonic.deviationReady=0');page.wait_for_function("document.querySelector('#harmonicState').textContent==='Frequency history warming up'");assert page.locator('#harmonicStability').inner_text()=='—' and page.locator('#harmonicDeviation').inner_text()=='—'
    page.evaluate('window.mockState.harmonic.ready=0');page.wait_for_function("document.querySelector('#harmonicState').textContent==='No supported harmonic candidate'");assert page.locator('#harmonicShare1').inner_text()=='—'
    page.evaluate('Object.assign(window.mockState.harmonic,{ready:1,stabilityReady:1,deviationReady:1})');page.wait_for_function("document.querySelector('#harmonicState').textContent==='Live harmonic fingerprint'")
    assert page.locator('#fxTone').inner_text()=='1012.5 Hz';assert page.locator('#fxShift').inner_text()=='-6.4 Hz';assert page.locator('#fxRepeat').inner_text()=='0.780'
    page.evaluate('window.mockState.effects.shiftReady=0;window.mockState.effects.repeatReady=0');page.wait_for_function("document.querySelector('#fxState').textContent==='Tone shift warming up'");assert page.locator('#fxShift').inner_text()=='—' and page.locator('#fxRepeat').inner_text()=='—'
    page.evaluate('window.mockState.effects.toneReady=0');page.wait_for_function("document.querySelector('#fxState').textContent==='No concentrated tone'");assert page.locator('#fxTone').inner_text()=='—'
    page.evaluate('Object.assign(window.mockState.effects,{toneReady:1,shiftReady:1,repeatReady:1})');page.wait_for_function("document.querySelector('#fxState').textContent==='Live acoustic cues'")
    assert page.locator('#perfFeature').inner_text()=='1.200 ms';assert page.locator('#perfP95').inner_text()=='4–5 ms';assert page.locator('#perfMiss').inner_text()=='3 / 100';assert page.locator('#perfState').inner_text()=='Within nominal budget';assert page.locator('#perfHistogram i').count()==17;assert page.locator('#score').inner_text()=='1.28';assert page.locator('#history tr').count()==2
    assert page.locator('#modelRows tr').count()==2;assert page.locator('#guardState').inner_text()=='Frozen · multiscale advisory';assert 'Locked' in page.locator('#modelRows tr').nth(1).inner_text()
    assert page.locator('#baselineScore').inner_text()=='1.48'
    assert page.locator('#scaleStatus').inner_text()=='Elevated advisory'
    page.evaluate('window.mockState.spectral.fluxReady=0');page.wait_for_function("document.querySelector('#spectralState').textContent==='Flux warming up'");assert page.locator('#spectralFlux').inner_text()=='—'
    page.evaluate('window.mockState.spectral.ready=0');page.wait_for_function("document.querySelector('#spectralState').textContent==='Waiting for usable audio'");assert page.locator('#spectralCentroid').inner_text()=='—'
    page.evaluate('window.mockState.spectral.ready=1;window.mockState.spectral.fluxReady=1');page.wait_for_function("document.querySelector('#spectralState').textContent==='Live spectral descriptors'");assert page.locator('#scaleValue2').inner_text()=='1.18×'
    page.wait_for_function("document.querySelector('#patternCurrent').textContent==='Harmonic'")
    assert page.locator('#patternDistribution .pattern-row').count()==6
    assert page.evaluate("patternKind({...latest,stale:1})===0 && patternKind({...latest,pattern:{ready:1,kind:99}})===0")
    assert 'Harmonic' in page.evaluate('patternCSV([historySample(latest)])')
    with page.expect_download() as pdl:
        page.locator('#patternExport').click()
    assert 'pattern_code,pattern_name' in Path(pdl.value.path()).read_text().splitlines()[0]
    page.select_option('#patternSpan','30');assert page.evaluate('patternRows().every(s=>Date.now()/1000-s.time<=30.1)')
    page.evaluate('window.mockState.pattern={ready:0,kind:0,candidate:1,streak:2}');page.wait_for_function("document.querySelector('#patternState').textContent==='Pattern warming up'")
    page.evaluate('window.mockState.pattern={ready:1,kind:2,candidate:2,streak:4}');page.wait_for_function("document.querySelector('#patternCurrent').textContent==='Harmonic'")
    assert page.locator('#conditionProgress').inner_text()=='P1 · 24.0 / 60 s';assert page.locator('#conditionCount').inner_text()=='10 / 60';assert '+0.60' in page.locator('#conditionRows tr').first.inner_text();assert 'Warming up' in page.locator('#conditionRows tr').nth(1).inner_text();assert page.locator('#conditionExport').get_attribute('href')=='/condition.csv'
    assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
    page.wait_for_function("document.querySelector('#longState').textContent==='Checkpoint saved'");assert page.locator('#longHours').inner_text()=='13 / 48';assert page.locator('#longPartial').inner_text()=='24 / 60 · 804 / 1440 min';assert page.locator('#longRows tr').count()==8;assert page.locator('#longExport').get_attribute('href')=='/long-history.csv'
    page.select_option('#longKind','days');assert page.locator('#longRows tr').count()==2;page.select_option('#longProfile','2');assert page.locator('#longRows tr').count()==0;page.select_option('#longKind','hours');assert page.locator('#longRows tr').count()==1;page.select_option('#longProfile','1')
    page.evaluate('window.mockLong.error=1;longFetchAt=0');page.wait_for_function("document.querySelector('#longState').textContent.includes('Flash warning')");page.evaluate('window.mockLong.error=0;window.mockLong.dirty=1;longFetchAt=0');page.wait_for_function("document.querySelector('#longState').textContent==='Changes awaiting checkpoint'");page.evaluate('window.mockLong.dirty=0;longFetchAt=0');page.wait_for_function("document.querySelector('#longState').textContent==='Checkpoint saved'")
    page.wait_for_function("document.querySelector('#profile17State').textContent==='Model library ready'")
    assert page.locator('#evalFpr').inner_text()=='1.0%';assert page.locator('#evalRecall').inner_text()=='80.0%';assert page.locator('#evalHit').inner_text()=='66.7%';assert page.locator('#evalLatency').inner_text()=='0.200 s';assert page.locator('#evalNormal').is_disabled();assert page.locator('#evalBins i').count()==18
    assert page.locator('#profile17Slots').inner_text()=='2 / 4';assert 'Fan low speed' in page.locator('#profile17Rows').inner_text()
    assert 'revision=1' in page.locator('#profile17Rows a').first.get_attribute('href')
    assert page.locator('#spectralState').inner_text()=='Live spectral descriptors';assert page.locator('#spectralCentroid').inner_text()=='1250.0 Hz';assert page.locator('#spectralShare1').inner_text()=='73.0%'
    assert page.locator('#relState').inner_text()=='ADC driver running';assert page.locator('#relLast').inner_text()=='Overflow / 0';assert page.locator('#relLoop').inner_text()=='3,600 B'
    page.evaluate('window.mockState.reliability.running=0;window.mockState.reliability.retryPending=1');page.wait_for_function("document.querySelector('#relState').textContent==='ADC retry pending'")
    page.evaluate('window.mockState.reliability.running=1;window.mockState.reliability.retryPending=0');page.wait_for_function("document.querySelector('#relState').textContent==='ADC driver running'")
    # V24 analytics: exact correlations, undefined constant/short series, readiness and CSV.
    page.wait_for_function("document.querySelector('#analyticsPairs').textContent!=='0'")
    page.evaluate("""() => {const t=Date.now()/1000;samples=Array.from({length:12},(_,i)=>({...latest,valid:true,time:t-4+i*.25,staticScore:i+1,temporalScore:2*i+1,predictionScore:12-i,recurrentScore:1}));renderAnalytics();}""")
    assert page.locator('#analyticsMatrix tbody tr').first.locator('td').all_inner_texts()==['1.00','1.00','-1.00','—']
    assert page.evaluate("analyticsPearson(samples.slice(0,7),analyticsFamilies.detectors[0],analyticsFamilies.detectors[1]).r===null")
    assert page.evaluate("analyticsValue({...latest,spectral:{...latest.spectral,fluxReady:0}},analyticsFamilies.shape[1])===null")
    assert page.evaluate("analyticsValue(latest,analyticsFamilies.bands[1])===73")
    page.select_option('#analyticsMode','frequencies');assert page.locator('#analyticsLegend input').count()==5
    page.locator('#analyticsLegend input').first.uncheck();assert page.evaluate('analyticsVisible[0]===false')
    page.select_option('#analyticsMode','bands');assert page.locator('#analyticsLegend input').count()==4
    page.select_option('#analyticsSpan','30');assert page.evaluate("analyticsRows().every(s=>Date.now()/1000-s.time<=30.1)")
    with page.expect_download() as dl:page.locator('#analyticsExport').click()
    import csv
    rows=list(csv.DictReader(Path(dl.value.path()).read_text().splitlines()));assert rows and 'spectral_shares_1_percent' in rows[0] and 'threshold' in rows[0]
    page.select_option('#analyticsMode','harmonics');assert page.locator('#analyticsLegend input').count()==4
    assert page.evaluate('analyticsValue(latest,analyticsFamilies.harmonics[0])===90')
    with page.expect_download() as hdl:page.locator('#analyticsExport').click()
    assert 'harmonic_coverage_percent' in Path(hdl.value.path()).read_text().splitlines()[0]
    page.select_option('#analyticsMode','fingerprint');assert page.locator('#analyticsLegend input').count()==2
    assert page.evaluate('analyticsValue(latest,analyticsFamilies.fingerprint[1])===12.5')
    with page.expect_download() as hdl:
        page.locator('#analyticsExport').click()
    assert 'harmonic_changePct' in Path(hdl.value.path()).read_text().splitlines()[0]
    page.select_option('#analyticsMode','orders');assert page.evaluate('analyticsValue(latest,analyticsFamilies.orders[0])===2')
    page.select_option('#analyticsMode','partials');assert page.locator('#analyticsLegend input').count()==6
    assert page.evaluate('analyticsValue(latest,analyticsFamilies.partials[1])===45')
    page.select_option('#analyticsMode','detuning');assert page.locator('#analyticsLegend input').count()==5
    assert page.evaluate('analyticsValue(latest,analyticsFamilies.detuning[1])===-.2 && analyticsValue(latest,analyticsFamilies.detuning[3])===null')
    with page.expect_download() as hdl:
        page.locator('#analyticsExport').click()
    assert 'harmonic_detunePct_2' in Path(hdl.value.path()).read_text().splitlines()[0]
    print('Mock history sample JSON bytes: full',page.evaluate('JSON.stringify({...latest,time:Date.now()/1000}).length'),'projected',page.evaluate('JSON.stringify(historySample(latest)).length'))


    page.select_option('#analyticsMode','detectors');page.select_option('#analyticsSpan','60')
    assert page.locator('.nmenu').first.is_hidden() and page.locator('#nbtn-monitor').get_attribute('aria-expanded')=='false'
    page.locator('#nbtn-monitor').click();assert page.locator('#nmenu-monitor').is_visible() and page.locator('#nbtn-monitor').get_attribute('aria-expanded')=='true'
    page.locator('#nbtn-models').click();assert page.locator('#nmenu-monitor').is_hidden() and page.locator('#nmenu-models').is_visible()
    page.keyboard.press('Escape');page.locator('#nbtn-models').press('ArrowDown');assert page.locator('#nmenu-models a').first.evaluate('e=>e===document.activeElement')
    page.keyboard.press('Escape');assert page.locator('#nmenu-models').is_hidden()
    page.locator('#nbtn-monitor').click();page.locator('.nav a[href="#analytics24"]').click();assert page.locator('.nav a[href="#analytics24"]').get_attribute('aria-current')=='location'
    assert page.locator('#nmenu-monitor').is_hidden() and 'active' in page.locator('#nbtn-monitor').evaluate('e=>e.parentElement.className')
    page.locator('#nbtn-device').click();page.mouse.click(5,400);assert page.locator('#nmenu-device').is_hidden() # outside click closes
    assert page.evaluate("[...document.querySelectorAll('.nmenu a')].every(a=>document.getElementById(a.getAttribute('href').slice(1)))")
    page.evaluate('window.scrollTo(0,0)')
    if len(sys.argv)>1:
        # Fill the same production chart with illustrative browser history for the screenshot only.
        page.evaluate('''() => {const t=Date.now()/1000;samples=Array.from({length:120},(_,i)=>{const a=1.1+.25*Math.sin(i*.22)+.12*Math.cos(i*.83)+5.7*Math.exp(-((i-73)**2)/7);return {...latest,valid:true,time:t-30+i*.25,scales:latest.scales.map((m,k)=>({...m,ratio:[.42,.73,1.18][k]+.12*Math.sin(i/(5+6*k))+.7*Math.exp(-((i-73-k*4)**2)/(10+40*k))})),effects:{...latest.effects,toneHz:1012.5+70*Math.sin(i/23),repetition:.55+.25*Math.sin(i/13)},staticScore:a,temporalScore:.65+.25*Math.sin(i*.22)+2.5*Math.exp(-((i-73)**2)/14),predictionScore:.82+.15*Math.sin(i*.22)+1.4*Math.exp(-((i-74)**2)/10),recurrentScore:.95+.12*Math.cos(i*.83)+2.0*Math.exp(-((i-76)**2)/25),score:a,smooth:1.05+2.1*Math.exp(-((i-78)**2)/70),heat:latest.heat.map((v,j)=>v+7*Math.sin(i*.1+j*.6)+16*Math.exp(-((i-73)**2)/20))}});renderCharts();document.querySelector('#connection').textContent='DEMO · Simulated telemetry';}''')
        page.screenshot(path=sys.argv[1],full_page=True,animations='disabled')
        if len(sys.argv)>2:
            page.evaluate("""() => {samples.forEach((s,i)=>{const k=i<19?1:i<48?2:i<60?3:i<64?4:i<95?5:2;s.pattern={ready:i%19!==0,kind:k,candidate:k,streak:4};});renderPatterns();}""")
            page.locator('#patterns27').screenshot(path=sys.argv[2],animations='disabled')
    def update(**kw):page.evaluate('(v)=>Object.assign(window.mockState,v)',kw)
    page.set_viewport_size({'width':390,'height':844});page.wait_for_timeout(300)
    assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
    assert page.locator('#scaleStatus').inner_text()=='Elevated advisory'
    # Sensitivity console: draft editing, presets, steppers, apply, apply & save, revert, log, validation
    page.wait_for_function("document.querySelector('#sensCurrent').textContent==='4.5'")
    assert page.locator('#sensDraft').inner_text()=='4.5' and page.locator('#sensLevel').inner_text()=='Balanced' and page.locator('#sensApply').is_disabled() and page.locator('#sensState').inner_text()=='Matches device'
    page.locator('.sens-presets button[data-t="65"]').click();assert page.locator('#sensDraft').inner_text()=='6.5' and page.locator('#sensRange').input_value()=='6.5' and page.locator('#sensApply').is_enabled() and page.locator('#sensState').inner_text()=='Draft not applied'
    assert page.locator('.sens-presets button[data-t="65"]').get_attribute('aria-pressed')=='true' and page.locator('#sensLevel').inner_text()=='Relaxed'
    page.locator('button[data-step="5"]').click();assert page.locator('#sensDraft').inner_text()=='7.0';page.locator('button[data-step="-1"]').click();assert page.locator('#sensNum').input_value()=='6.9'
    page.locator('#sensNum').fill('7.3');assert page.locator('#sensDraft').inner_text()=='7.3'
    page.locator('#sensNum').fill('15');assert page.locator('#sensNum').get_attribute('aria-invalid')=='true' and page.locator('#sensDraft').inner_text()=='7.3'
    page.locator('#sensNum').fill('');page.locator('#sensNum').press('Tab');assert page.locator('#sensDraft').inner_text()=='7.3'
    page.locator('#sensRange').evaluate("e=>{e.value='12';e.dispatchEvent(new Event('input',{bubbles:true}))}");assert page.locator('#sensDraft').inner_text()=='12.0'
    for _ in range(3):page.locator('button[data-step="5"]').click()
    assert page.locator('#sensDraft').inner_text()=='12.0' # clamped
    page.locator('#sensRevert').click();assert page.locator('#sensDraft').inner_text()=='4.5' and page.locator('#sensApply').is_disabled() and 'reverted' in page.locator('#sensLog').inner_text()
    page.locator('#sensRange').evaluate("e=>{e.value='8.2';e.dispatchEvent(new Event('input',{bubbles:true}))}");page.locator('#sensApply').click()
    page.wait_for_function("document.querySelector('#sensCurrent').textContent==='8.2'");assert page.evaluate('window.mockSens')==[82];assert 'Applied: threshold is now 8.2' in page.locator('#sensLog').inner_text() and page.locator('#sensApply').is_disabled() and page.locator('#threshold').inner_text()=='8.20'
    page.locator('.sens-presets button[data-t="30"]').click();page.locator('#sensApplySave').click();page.wait_for_function("document.querySelector('#sensLog').textContent.includes('Saved to flash')")
    assert page.evaluate('window.mockSens')==[82,30] and page.evaluate('window.mockCommands')==['s'] and page.locator('#sensCurrent').inner_text()=='3.0'
    update(fitting=1);page.wait_for_function("document.querySelector('#sensRange').disabled===false");page.locator('.sens-presets button[data-t="90"]').click();page.wait_for_function("document.querySelector('#sensApply').disabled");update(fitting=0);page.locator('#sensRevert').click()
    update(alarm=1);page.locator('.sens-presets button[data-t="90"]').click();page.wait_for_function("!document.querySelector('#sensApply').disabled");assert page.locator('#sensApplySave').is_disabled();update(alarm=0);page.locator('#sensRevert').click()
    assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
    page.locator('#sensClear').click();assert page.locator('#sensLog .logline').count()==0
    page.evaluate('window.mockSens=[];window.mockCommands=[]');page.locator('.sens-presets button[data-t="45"]').click();page.locator('#sensApply').click();page.wait_for_function("document.querySelector('#sensCurrent').textContent==='4.5'");update(threshold=4.5);page.evaluate('window.mockSens=[];window.mockCommands=[]')
    page.locator('#profile17Name').fill('Fan idle');page.wait_for_timeout(1200);assert page.locator('#profile17Name').input_value()=='Fan idle';page.locator('#profile17Rename').click();page.wait_for_function("document.querySelector('#profile17Message').textContent==='Saved'");assert 'Fan idle' in page.locator('#profile17Rows').inner_text()
    page.evaluate('window.mockProfileFail=true');page.locator('#profile17Name').fill('Unsaved');page.locator('#profile17Rename').click();page.wait_for_function("document.querySelector('#profile17Message').textContent==='Storage failed'");assert 'Fan idle' in page.locator('#profile17Rows').inner_text();page.evaluate('window.mockProfileFail=false')
    page.locator('#profile17File').set_input_files({'name':'test.sa17','mimeType':'text/plain','buffer':b'0'*7552});page.locator('#profile17Import').click();page.wait_for_function("document.querySelector('#profile17Slots').textContent==='1 / 4'");assert 'Imported' in page.locator('#profile17Rows').inner_text()
    page.evaluate('window.mockProfiles.profiles.pop();window.mockProfiles.revision++;profile17Fetch=0');page.wait_for_function("document.querySelector('#profile17Slots').textContent==='2 / 4'")
    assert page.locator('#profile23Replace').is_disabled() and page.locator('#profile23Delete').is_disabled()
    update(paused=1);page.select_option('#profile17Id','1');page.wait_for_function("!document.querySelector('#profile23Replace').disabled");assert page.locator('#profile23Delete').is_enabled()
    page.locator('#profile23Replace').click();page.wait_for_function("document.querySelector('#profile17Rows').textContent.includes('Replacement')");assert page.locator('#profile17Slots').inner_text()=='2 / 4';assert page.evaluate('window.mockHistoryPolicy')=='KEEP_OTHER_HISTORY'
    page.select_option('#profileHistoryPolicy','RESET_HISTORY');page.select_option('#profile17Id','2');page.locator('#profile23Delete').click();page.wait_for_function("document.querySelector('#profile17Slots').textContent==='3 / 4'");assert page.locator('#profile23Delete').is_disabled();assert page.evaluate('window.mockHistoryPolicy')=='RESET_HISTORY'
    page.evaluate("window.mockProfiles.profiles.push({name:'Fan high speed',hash:987654321});window.mockProfiles.revision++;profile17Fetch=0");page.wait_for_function("document.querySelector('#profile17Slots').textContent==='2 / 4'");update(paused=0)
    # Delete any profile: first/middle deletion renumbers later profiles and forces a full history reset
    update(paused=1);page.wait_for_function("!document.querySelector('#profile17Rows .rowdel').disabled")
    page.select_option('#profileHistoryPolicy','KEEP_OTHER_HISTORY');page.select_option('#profile17Id','1');page.locator('#profile23Delete').click()
    page.wait_for_function("document.querySelector('#profile17Slots').textContent==='3 / 4'");assert page.evaluate('window.mockHistoryPolicy')=='RESET_HISTORY';assert 'Fan high speed' in page.locator('#profile17Rows').inner_text()
    assert page.locator('#profile23Delete').is_disabled() and page.locator('#profile17Rows .rowdel').is_disabled() # the last remaining profile is protected
    page.evaluate("window.mockProfiles.profiles.push({name:'Fan low speed',hash:123456789});window.mockProfiles.revision++;profile17Fetch=0");page.wait_for_function("document.querySelector('#profile17Slots').textContent==='2 / 4'")
    page.wait_for_function("!document.querySelector('#profile17Rows .rowdel').disabled");page.locator('#profile17Rows tr').nth(0).locator('.rowdel').click()
    page.wait_for_function("document.querySelector('#profile17Slots').textContent==='3 / 4'");assert 'Fan low speed' in page.locator('#profile17Rows').inner_text() and 'Fan high speed' not in page.locator('#profile17Rows').inner_text()
    page.evaluate("window.mockProfiles.profiles.splice(0,9,{name:'Replacement',hash:777},{name:'Fan high speed',hash:987654321});window.mockProfiles.revision++;profile17Fetch=0");page.wait_for_function("document.querySelector('#profile17Slots').textContent==='2 / 4'");update(paused=0)
    assert 'Fan rattle' in page.locator('#clusters').inner_text();assert 'overlap' in page.locator('#clusters').inner_text()
    page.select_option('#eventFilter','1');assert page.locator('#history tr').count()==1;assert 'Fan rattle' in page.locator('#history').inner_text()
    page.select_option('#eventFilter','all');page.locator('#clusterLabel').fill('Motor hum');page.wait_for_timeout(650);assert page.locator('#clusterLabel').input_value()=='Motor hum'
    page.locator('#clusterFreeze').uncheck();page.locator('#clusterSave').click();page.wait_for_function("document.querySelector('#clusterFeedback').textContent==='Saved to flash.'");assert 'Motor hum' in page.locator('#clusters').inner_text();assert 'Adaptive' in page.locator('#clusters tr').first.inner_text()
    page.locator('#clusterLabel').fill('Unsaved');page.evaluate('window.mockLabelFail=true');page.locator('#clusterSave').click();page.wait_for_function("document.querySelector('#clusterFeedback').textContent.includes('Flash write failed')");assert 'Motor hum' in page.locator('#clusters').inner_text();page.evaluate('window.mockLabelFail=false')
    update(archiveRevision=2);page.wait_for_function("document.querySelector('#clusterSave').disabled");page.locator('#clusterReload').click();assert page.locator('#clusterLabel').input_value()=='Motor hum';assert not page.locator('#clusterSave').is_disabled()
    update(perf=dict(count=2,featureUs=5000,analysisUs=11000,outputUs=1000,meanUs=17000,p95Bin=17,bins=[0]*16+[2]));page.wait_for_function("document.querySelector('#perfState').textContent==='Budget exceeded'");assert page.locator('#perfP95').inner_text()=='≥16 ms'
    update(conditionFrames=0,conditionHistoryCount=0,condition=[dict(windows=0,discarded=0,lastMs=0,mean=0,peak=0,levelDelta=0,alarmPct=0,fast=0,slow=0,threshold=0)]*2);page.wait_for_function("document.querySelector('#conditionState').textContent==='Collecting first window'");assert page.locator('#conditionExport').is_hidden()
    update(alarm=1);page.wait_for_function("document.querySelector('#clusterSave').disabled");update(alarm=0);page.wait_for_function("!document.querySelector('#clusterSave').disabled")
    update(scales=[dict(enabled=0,ready=0,ratio=0,progress=0,fitBlocks=0,calBlocks=0)]*3);page.wait_for_function("document.querySelector('#scaleStatus').textContent==='Retraining needed'")
    update(scales=[dict(enabled=1,ready=0,ratio=0,progress=50,fitBlocks=10,calBlocks=4)]*3);page.wait_for_function("document.querySelector('#scaleStatus').textContent==='Warming up'")
    page.locator('#rollback').click();page.wait_for_function("document.querySelector('#guardState').textContent==='Paused'");assert 'Locked' not in page.locator('#modelRows').inner_text()
    page.select_option('#duration','5');page.locator('#learn').click();page.wait_for_function("document.querySelector('#command').textContent==='Command applied.'")
    assert page.evaluate('window.mockCommands')==['b','5'];assert 'Learning' in page.locator('#state').inner_text();assert page.locator('#score').inner_text()=='—'
    update(trainAccepted=5000,trainQuiet=4600,trainRejected=400,trainGaps=15,progress=53,splitQuiet=[4600,0,0]);page.wait_for_function("document.querySelector('#quality').textContent.includes('Mostly quiet')")
    update(fitting=1,fitPercent=75,fitPhase=4);page.wait_for_function("document.querySelector('#trainText').textContent.includes('Recurrent network')");assert page.locator('#learn').is_disabled();assert page.locator('#rollback').is_disabled()
    update(fitting=0,collecting=0,valid=1,stale=0,trainCapacity=1200,trainGoal=1200,trainAccepted=1200,trainQuiet=0,trainRejected=0,trainGaps=0,splitQuiet=[0,0,0],fitPercent=100);page.wait_for_function("document.querySelector('#duration').value==='1'");assert page.locator('#duration option[value=\"5\"]').is_disabled()
    page.locator('#evalReset').click();page.wait_for_function("document.querySelector('#evalCount').textContent==='0 / 32'");assert page.locator('#evalFpr').inner_text()=='—'
    page.locator('#evalNormal').click();page.wait_for_function("document.querySelector('#evalState').textContent==='Normal trial running'");assert page.locator('#learn').is_disabled() and page.locator('#evalReset').is_disabled() and page.locator('#profile17Rename').is_disabled();assert '2.00 / 60 s' in page.locator('#evalLive').inner_text()
    page.locator('#evalFinish').click();page.wait_for_function("document.querySelector('#evalCount').textContent==='1 / 32'");assert page.locator('#evalFpr').inner_text()=='0.0%';assert not page.locator('#evalExport').is_hidden()
    page.evaluate('window.mockState.evaluation.invalidated=1');page.wait_for_function("document.querySelector('#evalState').textContent.includes('reset required')");assert page.locator('#evalAbnormal').is_disabled()
    update(stale=1,valid=0);page.wait_for_function("document.querySelector('#state').textContent==='Telemetry stale'");assert page.locator('#conditionState').inner_text()=='No fresh telemetry';assert page.locator('#longState').inner_text()=='History unavailable';assert page.locator('#longExport').is_hidden();assert page.locator('#conditionRows tr').count()==0;assert page.locator('#perfFeature').inner_text()=='—';assert page.locator('#score').inner_text()=='—';assert page.locator('#learn').is_disabled();assert page.locator('#baselineScore').inner_text()=='—';assert page.locator('#scaleValue2').inner_text()=='—';assert page.locator('#rollback').is_disabled();assert page.locator('#clusterSave').is_disabled();assert page.locator('#profile17Rename').is_disabled();assert page.locator('#profile17Rows tr').count()==0
    update(stale=0,valid=1,boot=999,commandSequence=0);page.wait_for_function("document.querySelector('#command').textContent.includes('rebooted')")
    page.evaluate('window.mockOffline=true');page.wait_for_function("document.querySelector('#state').textContent==='Connection unavailable'");assert page.locator('#learn').is_disabled()
    assert page.locator('#conditionState').inner_text()=='No fresh telemetry';assert page.locator('#longState').inner_text()=='History unavailable';assert page.locator('#longRows tr').count()==0;assert page.locator('#conditionExport').is_hidden();assert page.locator('#perfState').inner_text()=='No fresh timing';assert page.locator('#evalState').inner_text()=='No fresh telemetry';assert page.locator('#evalExport').is_hidden() and page.locator('#evalNormal').is_disabled();assert page.locator('#spectralState').inner_text()=='No fresh telemetry';assert page.locator('#spectralFlux').inner_text()=='—';assert page.locator('#analyticsState').inner_text()=='Disconnected · retained history';assert page.locator('#analyticsMatrix tbody tr').first.locator('td').all_inner_texts()==['—']*4;assert not errors,errors
    assert page.locator('#relState').inner_text()=='No fresh telemetry';assert page.locator('#relHeap').inner_text()=='—'
    assert page.locator('#fxState').inner_text()=='No fresh telemetry' and page.locator('#fxTone').inner_text()=='—'
    assert page.locator('#harmonicState').inner_text()=='No fresh telemetry' and page.locator('#harmonicF0').inner_text()=='—' and page.locator('#harmonicChange').inner_text()=='—'
    assert page.locator('#patternCurrent').inner_text()=='—' and page.locator('#patternState').inner_text()=='No fresh telemetry'
    browser.close()
print('V26 harmonic panel readiness, shares, detuning, shape analytics export, reduced history payload, mobile layout and offline state passed')
print('Chromium evaluation metrics, reset, start/finish, active control gating, invalidation and disconnected states; profile library (name edit, draft, flash error, import, slots, backup URL, stale, V23 paused replacement and tail deletion), long-history panel (profile/resolution filters, flash warning, pending checkpoint, stale/offline states, CSV link), condition panel (trend, warm-up, stale, disconnect, CSV link), performance panel (normal, over-budget, stale, disconnected), label editing, filtering, draft preservation, flash failure, stale revision, alarm gating, desktop/mobile layout, multiscale advisory/warm-up/legacy, model health, rollback, training, commands, quality warnings, capacity, fitting, stale, reboot and disconnect tests passed.')

print("V27 pattern timeline, distribution, CSV, readiness and history policy passed")
