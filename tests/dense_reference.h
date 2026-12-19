// Original V8 DSP reference, with dense table renamed.
float refRe[N],refIm[N];
void referenceFFT() {
  for (int i = 1, j = 0; i < N; ++i) {
    int bit = N >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { std::swap(refRe[i], refRe[j]); std::swap(refIm[i], refIm[j]); }
  }
  for (int len = 2; len <= N; len <<= 1) {
    int step = N / len;
    for (int i = 0; i < N; i += len) {
      for (int j = 0; j < len/2; ++j) {
        int a = i+j, b = a+len/2, k = j*step;
        float tr = twRe[k]*refRe[b] - twIm[k]*refIm[b];
        float ti = twRe[k]*refIm[b] + twIm[k]*refRe[b];
        refRe[b] = refRe[a]-tr; refIm[b] = refIm[a]-ti;
        refRe[a] += tr; refIm[a] += ti;
      }
    }
  }
}

float denseWeights[MEL][N/2];
void initDense() {
  for(int i=0;i<N;++i) hann[i]=0.5f-0.5f*cosf(2*PI_F*i/(N-1));
  for(int k=0;k<N/2;++k) { twRe[k]=cosf(-2*PI_F*k/N); twIm[k]=sinf(-2*PI_F*k/N); }
  float edges[MEL+2], lo=hzToMel(60), hi=hzToMel(7600);
  for(int m=0;m<MEL+2;++m) edges[m]=melToHz(lo+(hi-lo)*m/(MEL+1));
  for(int m=0;m<MEL;++m) {
    float sum=0;
    for(int k=1;k<N/2;++k) {
      float hz=float(k)*FS/N;
      float w=fmaxf(0,fminf((hz-edges[m])/(edges[m+1]-edges[m]),
                            (edges[m+2]-hz)/(edges[m+2]-edges[m+1])));
      denseWeights[m][k]=w; sum+=w;
    }
    for(int k=1;k<N/2;++k) denseWeights[m][k]/=fmaxf(sum,0.001f);
  }
  // C1..C13, excluding C0 because overall level is a separate feature.
  for(int c=0;c<MFCC;++c) for(int m=0;m<MEL;++m)
    dct[c][m]=sqrtf(2.0f/MEL)*cosf(PI_F*(c+1)*(m+0.5f)/MEL);
}

bool denseFeatures(float x[],float &rms) {
  float dc=0, energy=0, peak=0;
  int clips=0;
  for(int i=0;i<N;++i) { dc+=audio[i]; clips+=(audio[i]<=5 || audio[i]>=4090); }
  dc/=N;
  for(int i=0;i<N;++i) {
    float a=audio[i]-dc; energy+=a*a; peak=fmaxf(peak,fabsf(a));
    refRe[i]=a*hann[i]; refIm[i]=0;
  }
  rms=sqrtf(energy/N);
  x[0]=20*log10f(fmaxf(rms,1));
  x[1]=peak/fmaxf(rms,1);
  referenceFFT();
  float power[N/2]={}, total=0;
  for(int k=1;k<N/2;++k) { power[k]=refRe[k]*refRe[k]+refIm[k]*refIm[k]; total+=power[k]; }
  // Relative eight-band spectrum, in dB relative to total FFT power.
  const float edges[BANDS+1]={0,125,250,500,1000,2000,3000,5000,8001};
  for(int b=0;b<BANDS;++b) {
    float p=0;
    for(int k=1;k<N/2;++k) if(k*float(FS)/N>=edges[b] && k*float(FS)/N<edges[b+1]) p+=power[k];
    spectrum[b]=10*log10f(fmaxf(p/fmaxf(total,1),1e-8f));
  }
  // 32 linear bins of 250 Hz each; same relative-power scale as the bars.
  for(int b=0;b<HEAT_BANDS;++b) {
    float p=0;
    for(int k=std::max(1,b*8);k<(b+1)*8;++k) p+=power[k];
    heat[b]=10*log10f(fmaxf(p/fmaxf(total,1),1e-8f));
  }
  float logMel[MEL];
  for(int m=0;m<MEL;++m) {
    float e=0;
    for(int k=1;k<N/2;++k) e+=denseWeights[m][k]*power[k];
    logMel[m]=logf(e/fmaxf(total,1)+0.000001f);
  }
  for(int c=0;c<MFCC;++c) {
    x[2+c]=0;
    for(int m=0;m<MEL;++m) x[2+c]+=dct[c][m]*logMel[m];
  }
  return clips>0;
}

