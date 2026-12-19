# Mathematical reference — SoundAnomaly V29

This reference describes the implemented firmware, not a theoretically optimal detector. Equations use Markdown/LaTeX notation; source identifiers are included for verification. Indexing starts at zero unless stated otherwise. Scores and thresholds are empirical engineering heuristics, not probabilities or certified fault limits.

## 1. Sampling and framing (`features`, `fft`)

Nominal sample rate $f_s=16000$ Hz, frame length $N=512$, hop $H_{hop}=256$. (The source constant `H=5` is the autoencoder hidden size, not hop size.)

$$T_w=N/f_s=32\ \mathrm{ms},\qquad T_h=H_{hop}/f_s=16\ \mathrm{ms},\qquad \Delta f=f_s/N=31.25\ \mathrm{Hz}.$$

A frame overlaps its predecessor by 50%. The nominal Nyquist frequency is 8 kHz; the implementation uses bins 1–255, not DC or the Nyquist bin. Actual ADC timing and anti-alias characteristics depend on hardware. Training considers every other frame, yielding nominal nonoverlapping 32 ms rows. Rail samples at <=5 or >=4090 (scaled 12-bit counts) mark a clipped frame. Nonfinite measurements and clipped frames are rejected for collection; clipping invalidates inference context.

For raw ADC counts $a_n$,

$$\mu=\frac1N\sum_{n=0}^{N-1}a_n,\quad u_n=a_n-\mu,\quad r=\sqrt{\frac1N\sum_n u_n^2},\quad p=\max_n|u_n|.$$

The first two features are

$$x_0=20\log_{10}(\max(r,1)),\qquad x_1=p/\max(r,1).$$

This is relative ADC-count level, not dB SPL. Quiet means RMS below `QUIET=5` counts. Quiet rows may be valid normal examples, but spectral terms are treated differently in fitting and inference.

The Hann window and FFT are

$$w_n=0.5-0.5\cos(2\pi n/(N-1)),\qquad X_k=\sum_{n=0}^{N-1}u_nw_n e^{-2\pi i kn/N},\quad P_k=|X_k|^2.$$

Define $P=\sum_{k=1}^{255}P_k$. The displayed band value is $10\log_{10}(\max(P_{band}/\max(P,1),10^{-8}))$. The eight bands have boundaries 0, 125, 250, 500, 1000, 2000, 3000, 5000 and 8001 Hz. Heatmap has 32 groups of eight FFT bins, skipping DC. No absolute calibration or raw audio playback is implemented.

## 2. Mel-frequency cepstral features (`initDSP`, `features`)

The Mel conversion is $m(f)=2595\log_{10}(1+f/700)$, inverse $700(10^{m/2595}-1)$. Choose 26 edges equally spaced in Mel between 60 and 7600 Hz. For filter $i$ with Hz edges $l_i,c_i,h_i$:

$$v_i(f)=\max\left(0,\min\left(\frac{f-l_i}{c_i-l_i},\frac{h_i-f}{h_i-c_i}\right)\right),\quad w_{ik}=\frac{v_i(k\Delta f)}{\max(0.001,\sum_{k=1}^{255}v_i(k\Delta f))}.$$

The source stores only nonzero weights (456 in host tests, versus 24*255=6120 dense products). Compute 24 log-filter energies:

$$L_i=\ln\left(\frac{\sum_k w_{ik}P_k}{\max(P,1)}+10^{-6}\right).$$

DCT coefficients 1–13 (C0 excluded):

$$C_c=\sqrt{2/24}\sum_{i=0}^{23}L_i\cos\left(\frac{\pi c(i+1/2)}{24}\right),\quad c=1,\ldots,13.$$

Feature vector $x=(x_0,x_1,C_1,\ldots,C_{13})\in\mathbb R^{15}$. V14 retains these definitions unchanged; changing feature order or scaling requires reconsidering saved models and cluster distances.

## 3. Training partitions and robust scaling (`fitModel`, `normalize`)

For $M$ accepted feature rows, first split $F_t=\lfloor2M/3\rfloor$, second boundary $C_t=M-\lfloor(M-F_t)/2\rfloor$. Use rows $[0,F_t)$ for model fitting, $[F_t,C_t)$ for residual calibration, $[C_t,M)$ for final score calibration. Temporal contexts and blocks must remain inside a split and be contiguous; `trainingTick` tracks discontinuities.

Define median absolute deviation $\operatorname{MAD}(v)=\operatorname{median}(|v_i-\operatorname{median}(v)|)$. The fitted center and scale are

$$c_j=\operatorname{median}(x_{ij}),\quad s_j=\max(s_{min,j},1.4826\operatorname{MAD}(x_{ij})).$$

Floors are 2.0 for level, 0.5 for crest and 0.65 for MFCCs. Exclude quiet rows from fitting nonlevel centers/spreads; if none exist use center zero and the floor. Normalization uses $z_j=\operatorname{clip}((x_j-c_j)/s_j,-30,30)$; for quiet frames set $z_{j>0}=0$. The factor 1.4826 makes MAD comparable to standard deviation under a normal distribution, but no normality assumption is guaranteed for real acoustics.

Define generic positive residual score $R(e;m,s)=\max(0,(e-m)/s)$, with residual center $m$ and MAD-based spread $s$ fitted on the middle region when sufficient samples exist. Define aggregation $A(v)=\max(|v_0|,\sqrt{\sum_{j=1}^{14}v_j^2/14})$. Where noted, use level only if quiet.

## 4. Static autoencoder (`forward`, `errorFor`, `trainStep`, `profileScore`)

15 inputs, 5 hidden tanh units, 15 linear outputs; 170 parameters (=75+5+75+15).

$$h=\tanh(W_1\operatorname{clip}(z,-8,8)+b_1),\quad \hat z=W_2 h+b_2,\quad e_{AE}=\sqrt{\frac1{15}\sum_{j=0}^{14}(\hat z_j-z_j)^2}.$$

Initial fitting uses 24 epochs, learning rate 0.012, at most 2,400 randomly shuffled fitting rows per epoch. The training loss uses the target clipped to [-8,8], unlike inference error which uses normalized $z$ directly. Output error is clipped to [-4,4] before multiplication by 2/15, hidden gradients to [-2,2]; update parameters by gradient descent. The exact update order is in `trainStep`.

Residual calibration uses nonquiet rows in the middle split; if >=10, center is median and spread max(0.15, 1.4826 MAD); otherwise center 0.5 and spread 0.25. For nonquiet input,

$$S_{static,raw}=\max(|z_0|,R(e_{AE};m_{AE},s_{AE})).$$

For quiet input this is $|z_0|$ only. The level term keeps the AE from completely ignoring a large level change.

## 5. Temporal differences (`fitTemporal`, `temporalResidual`)

Lag lengths $\ell\in\{8,32\}$ inference hops, i.e. 128 and 512 ms. Training uses 4 or 16 rows of 32 ms. Fit robust centers $c^\ell_j$ and MAD scales $s^\ell_j$ on same-split differences $x_t-x_{t-\ell}$, with the original feature floors. For nonlevel dimensions exclude pairs with a quiet endpoint.

$$v_j=\frac{x_{t,j}-x_{t-\ell,j}-c^\ell_j}{s^\ell_j},\qquad e_\ell=A(v).$$

Use $|v_0|$ if either endpoint quiet. Fit residual medians and scales (floor 0.6) on at least 32 suitable middle-region pairs. Live temporal score is the largest positive residual score among available lags. A lag is evaluated only with stable same-profile history whose earlier frame had a normal static score. Unavailable scores contribute zero, with separate readiness flags.

## 6. AR(2) predictor (`fitPredictor`, `predictionResidual`)

For each feature independently, predict normalized value using past 32 and 64 ms samples. Fit on contiguous triples; nonlevel dimensions exclude quiet triples. Let $u_t,v_t,y_t$ be normalized features at $t-32$, $t-64$, $t$ ms, each clipped to [-8,8] for fitting. Find coefficients $a,b,\beta$ minimizing

$$\sum_t(y_t-\beta-a u_t-b v_t)^2+0.02n(a^2+b^2).$$

The intercept is not penalized. With centered covariances $C_{uu},C_{vv},C_{uv},C_{uy},C_{vy}$ as sums, solve the two-by-two system

$$\begin{bmatrix}C_{uu}+0.02n&C_{uv}\\ C_{uv}&C_{vv}+0.02n\end{bmatrix}\begin{bmatrix}a\\b\end{bmatrix}=\begin{bmatrix}C_{uy}\\C_{vy}\end{bmatrix},\qquad \beta=\bar y-a\bar u-b\bar v.$$

At least 32 eligible triples are needed per dimension to fit coefficients; singular determinants <=1e-9 retain zero slopes. Per-feature residual scale is $\max(0.5,1.4826\operatorname{median}(|y-\hat y|))$ on fitting rows (median absolute residual, not centered MAD). Inference clips the two predictors to [-8,8], but uses the unclipped standardized target. Form residual vector $v_j=(y_j-\hat y_j)/s_{res,j}$ and $e=A(v)$, or level only if any endpoint quiet. Middle calibration needs >=32 valid triples, with MAD spread floor 0.6. Live predictor requires stable same-profile context and earlier normal static evidence.

## 7. Elman recurrent network (`recurrentForward`, `fitRecurrent`)

For eight previous normalized feature vectors at 32 ms spacing, $h_0=0$ and

$$h_{k+1}=\tanh(W_x\operatorname{clip}(z_k,-8,8)+W_h h_k+b_h),\quad \hat z_t=W_y h_8+b_y.$$

Six hidden neurons; 237 parameters (=90+36+6+90+15). Context reaches 256 ms back. Training uses 12 epochs, learning rate 0.008, at most 2,400 evenly spaced targets per epoch with random cyclic offset; quiet/gapped sequences excluded. BPTT unrolls all eight steps; clipping bounds gradients and recurrent weights ([-1.5,1.5]). At least 64 fitting sequences and 32 middle-region residuals are required for an enabled predictor. Residual $e=A(z_t-\hat z_t)$, center median and spread floor 0.25. Live context must be nonquiet, same profile and prior static-normal. The recurrent hidden state is rebuilt for each inference, not carried indefinitely.

## 8. Final score calibration and profile selection (`calibrateModel`, `guardedScore`)

In the final chronological split, combine the original uncalibrated static, temporal, AR(2) and RNN scores using maximum; unavailable components are skipped. Sort $n$ final scores ascending, take zero-based index $\lfloor0.99(n-1)\rfloor$ (note this differs from the scale-model nearest-rank convention), denote value $q$.

$$\kappa=\operatorname{clip}((q+0.75)/4.5,1,30).$$

Each primary detector score is divided by $\kappa$. For baseline and working static scores $B,W$ (already calibrated), guarded score $S_s=\max(W,0.8B)$. Select the profile with minimum guarded static score; retain current profile when its score is <0.7 threshold and no more than 0.25 above the best candidate. Temporal context is reset or gated at profile changes. With selected profile, the primary score is

$$S_t=\max(S_s,S_{temporal},S_{AR2},S_{RNN}).$$

The empirical calibration does not imply a 1% false-positive rate: adjacent samples are correlated, runtime selection and readiness differ from calibration, and the environment can change.

## 9. Alarm persistence (`processFrame`)

Default threshold $T=4.5$, adjustable by 0.5 in [2,12]. Smoothed score $U_t=0.9U_{t-1}+0.1\min(S_t,2T)$.

Trigger if three consecutive scores >=T, or current score >=2T, or $U_t\ge0.85T$ and $S_t\ge0.8T$. Clear after eight consecutive frames with $S_t<0.7T$ and $U_t<0.65T$. At nominal cadence, three hops correspond to 48 ms and eight to 128 ms of updates; actual detection latency depends on frame alignment, detector readiness, acquisition and processing. Clip/invalid/gap resets evidence and interrupts any current event. Multiscale and drift advisories do not directly trigger the primary alarm.

## 10. Slow drift and protected adaptation (`updateDrift`, `adaptationGate`, `onlineUpdate`)

Fit mean $d_0$ of normalized, clipped [-8,8] feature vectors in fitting region. Initialize per-profile running mean $d$ to $d_0$, update on accepted stable normal frames:

$$d_t=d_{t-1}+(\operatorname{clip}(z_t,-8,8)-d_{t-1})/1875,\qquad D=A(d_t-d_0).$$

Readiness after 1875 qualifying hops (~30 s of accepted frames), advisory at 1.5. Gaps between qualifying frames make the real-time interval longer. Drift gate for adaptation requires $D<1$ and readiness. Other eligibility: no alarm/recent alarm, nonquiet, stable profile, sequence readiness for fitted detectors, all ready scales below one, current, smoothed and baseline scores below 0.55T. Require 125 consecutive eligible hops; every eighth accepted update trains on current row and one randomly chosen original anchor, using learning rate 0.0006. The 16 anchors are selected uniformly by index from the fitting region.

Check every candidate against fixed baseline parameters $\theta_0$:

$$D_w=\sqrt{\frac1{170}\sum_i(\theta_i-\theta_{0i})^2}\le0.04,\qquad e_{new,a}\le1.15e_{base,a}+0.12\quad \forall a\in\{1,\ldots,16\}.$$

Nonfinite values or violations restore fitted baseline, lock that profile's adaptation and increment rollback/rejection counters. Static score floor still preserves 80% of original baseline evidence. These are engineering constraints; they cannot guarantee the original fault detection behavior. Only fitted model saved, working copy temporary.

## 11. Multiscale advisory models (`fitScales`, `updateScales`)

Use 8, 32, 128 consecutive normalized rows at 32 ms cadence: 0.256, 1.024, 4.096 seconds. Nonoverlapping block mean $b_j=\sum_{i=1}^{L}z_{ij}/L$. Fit centers $m_j$ and spreads $s_j=\max(0.25,1.4826\operatorname{MAD}(b_j))$ on complete fitting blocks. The block distance is $D=A((b-m)/s)$, with elementwise division.

Final calibration requires at least four complete blocks, as does fitting. Sort final distances $d_{(1)}\le\ldots\le d_{(n)}$. Limit $Q=\max(4.5,d_{(\lceil0.99n\rceil)}+0.75)$, ratio $r=D/Q$. Ready ratio >=1 is elevated. The latest completed block's ratio is held until the next block completes, reset on context discontinuity. A scale with too few blocks is disabled; quick collection cannot support the longest scale. A few calibration blocks provide weak evidence, not reliable tail probabilities. The ratio gates adaptation but not primary alarm state. No extra FFT or new network is computed.

## 12. Recurring fingerprints and V13 labels (`accumulateFingerprint`, `classifyFingerprint`)

During an alarm, accumulate only frames with $S\ge0.8T$. For $m$ accepted frames of the event, fingerprint $f=\sum_i x_i/m$, using raw extracted features, not profile-normalized features. Incremental mean update $f_m=f_{m-1}+(x_m-f_{m-1})/m$; source caps denominator count at 1,000,000, so longer events become a bounded-rate running update rather than exact full mean. Interrupted events do not update clusters; empty/nonfinite fingerprints are unassigned.

Distance between fingerprints (fixed scales allow comparisons across normal profiles):

$$d(f,c)=\sqrt{\frac1{15}\sum_{j=0}^{14}\left(\frac{f_j-c_j}{s_j^*}\right)^2},\qquad s^*=(4,1,1.5,\ldots,1.5).$$

Assign to nearest existing centroid with $d\le R=1.5$ (tie favors later index). If no such match and capacity <12, create a group with $c=f$, count 1. Otherwise group zero (unassigned). On match increment saturating event count $n$. An unfrozen centroid updates by

$$c\leftarrow c+\frac{f-c}{\min(n,30)}.$$

With count <=30 this is the usual incremental mean; afterward the fixed rate 1/30 favors recent observations. **V13 frozen centroid:** update count but hold $c$ fixed. Unfreezing resumes the formula using accumulated count. Names and freeze flags are metadata; no supervised loss, retraining or alarm suppression occurs. A user label can be wrong and a group may mix sounds.

Nearest gap for group $i$ is $g_i=\min_{j\ne i}d(c_i,c_j)$. Use -1 for no other group. Since $d$ is weighted Euclidean distance, radius-R balls may intersect when $g_i\le2R=3$. This is a geometric warning, not an event-level confidence score. Nearest-gap values are recomputed after center creation/update and archive load/clear, not per audio hop.

## 13. Evaluation and limits

Test performance using held-out real normal runs and independently verified, safely collected unusual examples. Record alarms per operating hour, detection event recall, latency distributions, false negatives, acquisition overflows and processing budget; avoid treating correlated frame counts as independent trials. No real acoustic training corpus was supplied and no physical board testing was performed for this release. Host synthetic tests verify selected equations, cadence, guards and persistence logic, not real-world accuracy. Use V13 for experimental monitoring rather than safety-critical decisions.


## 14. Packed real FFT and frame latency (V14)

Let $y_n=u_nw_n$, $M=N/2=256$, and $v_m=y_{2m}+i y_{2m+1}$. Compute the length-$M$ DFT $Z_k$ of $v_m$. For $k=1,\ldots,M-1$, set $A=Z_k$, $B=\overline{Z_{M-k}}$, $W_k=e^{-2\pi i k/N}$. The even and odd subsequence transforms are $E_k=(A+B)/2$ and $O_k=(A-B)/(2i)$. Then

$$X_k=E_k+W_k O_k=\tfrac12(A+B-iW_k(A-B)),\qquad P_k=|X_k|^2.$$

This is the same real-signal DFT as in section 1, with a different floating-point evaluation order. Only bins 1–255 are required. The nominal frequency resolution remains 31.25 Hz. Radix-2 butterfly count is $(L/2)\log_2 L$: 2304 at $L=512$, 1024 at $L=256$. Of the 1024 packed-transform butterflies, $\sum_{j=1}^8 M/2^j=255$ use unity twiddles. The reduction of 55.56% in butterfly count does not include 255 reconstruction operations and is not a measured runtime speedup.

For each completed frame let $t_f,t_a,t_o$ denote feature, subsequent analysis, and output times. $t=t_f+t_a+t_o$; nominal utilization is $100t/16000$ percent when times are in microseconds. The histogram index is $b=\min(16,\lfloor t/1000\rfloor)$, so $b=16$ includes all $t\ge16000$. The integer mean is $\lfloor\sum t/n\rfloor$. The P95 bucket is the smallest $b$ with $\sum_{j=0}^b h_j\ge n-\lfloor n/20\rfloor$ (nearest-rank empirical percentile). The reported upper edge is $b+1$, except the last bucket denotes >=16 ms without a finite upper bound. These metrics are cumulative and do not include ADC reads, overlap copying, fitting, flash pauses or profiling bookkeeping after the measured endpoint.


## 15. Acoustic condition summaries and descriptive trends (V15)

These statistics observe the existing fixed-baseline score of the selected profile $p$. Specifically, `guardedScore()` calculates `lastBaseline=profileScore(base,x,quiet,ignored)/base.calibration`. With $z_0$ the normalized level and $e$ the fixed autoencoder reconstruction error, the numerator is the maximum of $|z_0|$ and the nonnegative standardized reconstruction error (the latter omitted for quiet frames). This is not the combined alarm score. Selection still uses guarded static evidence; the baseline weights themselves are unchanged.

Let $N_c=3750$ valid contiguous hops for one profile, each at nominal hop period $T_h=0.016$ s, so $N_c T_h=60$ s. The audio frames overlap; this is not 3,750 independent samples. Let $b_t$ be the baseline score, $x_{t,0}$ the relative log-RMS feature, $\mu_{p,0}$ its fitted median, and $a_t\in\{0,1\}$ the existing alarm state after the current frame. The reporting-only clipped variables are

$$u_t=\min(100,\max(0,b_t)),\qquad v_t=\min(120,\max(-120,x_{t,0}-\mu_{p,0})).$$

For each completed window $k$ of this profile:

$$m_k=\frac{1}{N_c}\sum_t u_t,\quad h_k=\max_t u_t,\quad \ell_k=\frac{1}{N_c}\sum_t v_t,\quad q_k=\frac{100}{N_c}\sum_t a_t.$$

The first two are capped dimensionless baseline error statistics, $\ell_k$ is signed mean relative dB difference (not a calibrated SPL difference), and $q_k$ is the share of alarm-active frames in percent (not a probability or event count). The original alarm and adaptation calculations do not use these clipped values. Sensitivity changes discard partial windows so the threshold is constant within a window; alarm state may reflect preceding hysteresis.

For each profile independently, initialize $E^f_1=E^s_1=m_1$. For later completed windows:

$$E^f_k=E^f_{k-1}+\tfrac13(m_k-E^f_{k-1}),\qquad E^s_k=E^s_{k-1}+\tfrac{2}{31}(m_k-E^s_{k-1}).$$

These are the exponential averages with conventional span parameters 5 and 30 ($\alpha=2/(n+1)$). The dashboard trend is $D_k=E^f_k-E^s_k$, displayed only when $k\ge5$. The span is in observed completed windows, not elapsed minutes unless windows are consecutive with no gaps. The slow estimate is still settling at five observations. A constant stream gives $D=0$ after initialization or convergence; a sustained step produces a transient difference and then approaches zero even if absolute error remains elevated. Therefore inspect the latest absolute mean/peak as well as the trend. There is no extrapolated time-to-failure, fault threshold or calibrated risk.

Acquisition gaps, clipping/nonfinite observations, switching profiles, training transitions, and changes of sensitivity discard partial windows. The averages skip missing windows and are never imputed; this introduces possible coverage bias. Overlapping audio frames and autocorrelation preclude treating the frame count as an independent statistical sample size. All 60 history rows are volatile and chronological across profiles, and per-profile counts/EMAs may outlive older rows overwritten in the ring. Profile erase or reboot resets summaries. Validate trends using independently observed operating conditions and controlled, safe acoustic experiments before drawing maintenance conclusions.


## 16. Persistent observation-hour and observation-day statistics (V16)

The long-history accumulator consumes only completed V15 windows. Let a profile have valid completed minute-window means $m_i$, peaks $p_i$, and mean relative-level differences $l_i$. Each minute contains exactly $N_c=3750$ valid hops, so each has equal statistical weight. For block length $K=60$ (hour) or $K=1440$ (day):

$$M_K=\frac{1}{K}\sum_{i=1}^{K}m_i,\qquad P_K=\max_{1\le i\le K}p_i,\qquad L_K=\frac{1}{K}\sum_{i=1}^{K}l_i.$$

Because all included minute windows have equal size, $M_K$ equals the mean of the capped fixed-baseline scores over their included frames (apart from floating-point accumulation error). $P_K$ equals their maximum capped score. $L_K$ is the arithmetic mean of relative logarithmic level differences, not an average of linear acoustic power or a calibrated SPL. Each hour includes $225,000$ valid hops; each day includes $5,400,000$ valid hops, corresponding to 3,600 or 86,400 nominal observation seconds. Overlap means hops are not independent statistical samples.

`LongAccum` stores $k$, $S_m=\sum m_i$, $P=\max p_i$, and $S_l=\sum l_i$. Each minute updates the state with $k\leftarrow k+1$, $S_m\leftarrow S_m+m_i$, $P\leftarrow\max(P,p_i)$, $S_l\leftarrow S_l+l_i$. At $k=K$, emit $(S_m/K,P,S_l/K)$ and reset that accumulator. Independent counters run in parallel by profile and resolution. Day blocks are accumulated directly from minute windows, not reconstructed from the retained hour ring. Checkpointing stores partial sums and counts without resetting their progression. Interrupted minute windows, device-off periods, training and other profiles add no observations. The model's baseline weights remain fixed, but profile selection may change which windows qualify. The count-to-time conversion is nominal acquisition time, not measured continuous wall time.

The two shared circular histories retain 48 and 14 completed blocks respectively; each insertion advances the head modulo the capacity and overwrites the oldest row when full. Their order remains valid within each resolution even across boot and uptime changes. A record's boot ID/uptime identifies the last included minute; no start-time reconstruction or gap interpolation is possible. The V15 EMAs are not persisted by V16; a new boot starts their initialization again. Long-history records are descriptive; no additional alarm threshold or trend-to-failure model is used. Alarm share is deliberately omitted at this timescale because changes in sensitivity can make percentages incomparable.

For an always-eligible device the 900,000 ms minimum interval between automatic attempts permits at most roughly 96 automatic long-history checkpoint attempts per 24 hours of uptime (manual saves are additional; other archive/profile writes are separate). Each checkpoint payload is 1,660 host-ABI bytes, with two alternating slots. This is a write-frequency bound, not an estimate of flash erase cycles or lifetime; NVS metadata, garbage collection, write failures and spare pages matter. Busy states or power loss can cause a larger gap between durable checkpoints, and selection bias from discarded windows can dominate the interpretation of long-term trends.


## 17. Model identity, integrity and portable backups (V17)

There is no new learning algorithm or scoring term. The exported fitted parameters are the same fixed baseline $\theta_0$ used in V11–V16; the imported working model is initialized to $\theta_0$, not to the exported device's temporary adaptive weights. Normalization, detector calibration and optional multiscale parameters are retained without arithmetic transformation. This preserves the model representation on compatible builds, not the distribution of sound in a different environment.

The existing 32-bit FNV-1a hash operates over native byte arrays. For bytes $b_0,\dots,b_{n-1}$, initialize $h_0=2166136261$ and update:

$$h_{i+1}=((h_i\mathbin{\oplus}b_i)\times16777619)\bmod 2^{32}.$$

A model identity hashes the fitted `Model` bytes. The backup checksum hashes the preceding bytes of the `ProfileBackup` record (including schema/size fields, optional scale data and name). A scale model hash must match the fitted model when present. The name record has its own checksum and per-slot model hash. The checksum is not a cryptographic signature; collisions exist, and a modified record can have a recomputed checksum. Duplicate fitted model detection uses exact byte equality, not just hash equality. No authenticity, probability of correctness, or guarantee of acoustic equivalence is inferred from these hashes.

Each binary byte is represented by two hexadecimal digits: high nibble $\lfloor b/16\rfloor$ and low nibble $b\bmod16$. Thus a 3,776-byte host layout requires 7,552 text characters, excluding the terminating C string null. Encoding is reversible and does not quantize model floats. Validation checks shape/version, finite and bounded model values, positive scale floors, calibration ranges and optional enabled-scale parameters. Those checks reject malformed numbers, not statistically bad or inappropriate models. Model names are metadata and never enter feature space, the anomaly score or clustering distance. Compare scores on independently collected representative observations before using an imported profile for condition monitoring.


## 18. Labeled-trial evaluation (V18)

For each completed operator-labeled trial $r$, let $n_r$ be the valid hop count ($1\le n_r\le3750$), $y_r\in\{0,1\}$ the supplied normal/abnormal label, and $a_{r,i}\in\{0,1\}$ the **primary alarm state after hysteresis** at zero-based hop $i$. The trial alarm count is $A_r=\sum_{i=0}^{n_r-1}a_{r,i}$. Labels are not passed into the model, normal-profile selection, training or event clustering.

Frame-level descriptive confusion counts are

$$TP=\sum_{r:y_r=1}A_r,\quad FN=\sum_{r:y_r=1}(n_r-A_r),$$
$$FP=\sum_{r:y_r=0}A_r,\quad TN=\sum_{r:y_r=0}(n_r-A_r).$$

Normal alarm-frame rate $FP/(FP+TN)$ and abnormal alarm-frame recall $TP/(TP+FN)$ are shown on the dashboard. The offline tool additionally calculates precision $TP/(TP+FP)$, $F_1=2TP/(2TP+FP+FN)$ and balanced frame accuracy $\frac12(TP/(TP+FN)+TN/(TN+FP))$. Zero denominators are undefined (dash on dashboard, JSON null offline). Precision depends on the prevalence of labeled abnormal frames in the experiment. Counts weight trials by their duration; they are not equal-weight trial accuracies. FP counts represent frames in an alarm state, not independent false alarm events or a rate per hour.

For the trial-level measure define $h_r=\mathbf1[A_r>0]$. Abnormal trial detection rate is $\sum_{r:y_r=1}h_r / \#\{r:y_r=1\}$; the analogous normal-trial fraction measures trials with any false alarm. Trial duration matters, because longer trials offer more opportunities to observe an alarm. Only detected trials have a first-alarm index $k_r=\min\{i:a_{r,i}=1\}$. Nominal first-alarm delay is $16k_r$ milliseconds, and the dashboard averages this over detected abnormal trials only; the offline tool also reports the median. An alarm on the first frame gives zero by this indexing convention, not a zero-latency physical detector. Misses have no first-alarm index (empty CSV cell) and do not enter the delay mean/median. Report hit rate alongside delay to avoid censoring bias. The 16 ms hop comes from $256/16000$ seconds; audio buffering, operator reaction, command transport and scheduler timing prevent treating this as physical onset latency.

For each valid hop, let $S_{r,i}$ be the instantaneous combined primary score (not its smoothed value or alarm state) and $T>0$ the fixed session threshold. `Evaluation::record` uses the bin index

$$b_{r,i}=\min(8,\lfloor2S_{r,i}/T\rfloor).$$

Bins correspond to normalized half-open intervals $[0,0.5),[0.5,1),\ldots,[3.5,4)$ and $[4,\infty)$. Sum counts independently by label, then divide each count by the corresponding total completed frames for the histogram proportions. Instantaneous score ratios >=1 are not necessarily alarm-active, since primary alarm logic also uses persistence, smoothing and recovery hysteresis. This histogram does not implement a ROC/AUC estimator or threshold optimization. Export stores trial counts and peaks but not individual scores or histogram bins.

At 32 trials × 3,750 hops, a session has at most 120,000 completed hops (1,920 nominal observation seconds). All incomplete trial contributions are discarded on a gap, invalid score or empty manual finish. Fixed model library, threshold and paused adaptation help comparability; labels are still human annotations, not sensor-verified ground truth. Models may be selected automatically per frame. The start restriction (alarm clear) and discarded-trial exclusion may bias observations, especially in difficult acoustic conditions. Frames overlap by 50% and can be highly autocorrelated; do not calculate independent-sample confidence intervals from the raw frame count. Use repeated independent trials with representative normal and abnormal conditions and document discarded observations. Keep threshold tuning separate from final evaluation; none of these metrics has yet been validated using real-world recordings or physical ESP32 measurements.


## 19. Spectral descriptors (`SpectralAnalysis::update`)

Reuse power $P_k=|X_k|^2$ of the Hann-windowed FFT, for $k=1,\ldots,255$. Exclude DC and Nyquist. Define $f_k=k f_s/N=31.25k$ Hz and normalized power $p_k=P_k/\sum_{j=1}^{255}P_j$. Reject negative/nonfinite powers, nonpositive/nonfinite total, or otherwise unusable input.

Dominant frequency: $f_{\arg\max_k P_k}$ (ties select the lowest bin). Centroid: $\mu=\sum_k f_k p_k$. Bandwidth: $\sigma=\sqrt{\sum_k p_k(f_k-\mu)^2}$. The implementation computes moments in bin coordinates and clamps the variance at zero before the square root to mitigate roundoff. The 85% roll-off is the first bin $r$ for which $\sum_{k=1}^r p_k\geq0.85$, reported as $f_r$.

Normalized Shannon entropy:

$$H=-\frac{\sum_{k:p_k>0} p_k\ln p_k}{\ln255}.$$

A single populated bin has entropy zero; all 255 equally populated bins have entropy one. This describes power concentration, not source identity or temporal randomness.

The spectral flux used here is symmetric half-L1 distance (total variation), rather than squared flux or positive-only flux:

$$D_t=\frac12\sum_{k=1}^{255}|p_{k,t}-p_{k,t-1}|.$$

The triangle inequality gives $0\leq D_t\leq1$ for normalized nonnegative powers. Zero means identical distributions; one means nonoverlapping supports. The frame interval is nominally 16 ms. Reset after a discontinuity or unusable input; the first valid frame has no flux. Multiplying all powers by the same positive factor leaves the normalized distribution unchanged in exact arithmetic.

For band $B$, the relative share is $q_B=\sum_{k\in B}p_k$. The disjoint bin intervals are 1–15, 16–63, 64–127 and 128–255 (below 500 Hz, 500–2,000 Hz, 2–4 kHz and 4–8 kHz, lower endpoints included and upper excluded). Shares sum to one up to floating-point and serialization error. A two-bin example with equal power at 1 and 3 kHz has centroid 2 kHz, bandwidth 1 kHz and roll-off 3 kHz. Actual Hann-windowed signals can spread energy across bins. The descriptor pass uses linear time in the number of bins, one retained normalized spectrum, and no new transform. These descriptors are observational only and are not part of the 15-dimensional learned feature vector.


## 20. Runtime reliability counters and time arithmetic

The anomaly score and calibration equations are unchanged. Runtime diagnostics do not enter inference or training. Define $q_k$ as the consecutive empty/timeout read count: $q_{k+1}=q_k+1$ after such a read, and zero after a well-formed nonempty read or successful start. At $q≥3$, request ADC recovery. Counters are saturating unsigned integers: $c_{new}=\min(c+1,2^{32}-1)$, with the increment skipped at the maximum to avoid overflow. An acquisition fault may generate multiple stage errors, so faults, recovery requests, retry attempts and successful starts have distinct denominators and are not directly success probabilities.

For scheduling, `uint32_t(now - retryAt)` computes elapsed ticks modulo $2^{32}$. Attempt recovery if that difference is at least 1,000 ms and a retry is pending. This is safe across the normal 32-bit millisecond wrap for checks made within a single wrap interval; it does not measure a gap longer than the wrap interval. The requested backoff is a lower bound, not a guarantee of exact acquisition downtime. Loop scheduling and the driver itself add latency. Three 100 ms read timeouts nominally consume up to roughly 300 ms of read waits (empty reads may return sooner), excluding other work; acquisition is not valid during the interrupted frames.

At sampled times $t_i$, the internal heap diagnostic is $H_{min}=\min_i H(t_i)$, and the largest-free-block diagnostic is $B_{min}=\min_i B(t_i)$. A sampled minimum can miss short-lived lows between observations. ESP-IDF stack high-water marks are minimum unused stack bytes over each task's lifetime so far, as reported by the runtime. These are resource measurements, not calibrated failure probabilities or safety margins. No real-time deadline or hardware reliability guarantee follows from host tests.


## 21. Refactor equivalence and mathematical invariants

V21 does not introduce a new mathematical model. Sections 1–20 remain the implemented equations. The V20 implementation was partitioned into private modules without changing arithmetic expressions, floating-point operation ordering within functions, training constants, feature dimensions, thresholds, or state update rules. In particular, the sampling frequency remains $f_s=16000$ Hz, the real FFT window $N=512$, hop $H_{hop}=256$, feature dimension $F=15$, autoencoder hidden size 5 and recurrent hidden size 6. The four primary detector scores and their existing calibrated maximum remain unchanged; multiscale and spectral values remain observational/advisory as before.

For identical initial state $s_0$, input sequence $x_1,\ldots,x_n$, commands and runtime conditions, the intended deterministic algorithm satisfies $s_{t+1}=G(s_t,x_{t+1})$ in both releases. Source-level identity of $G$ is checked against V20 after reversing the documented entry-point, path and branding edits. This does not imply bit-identical target binaries or identical real-time execution: compiler, library, timing, task interleaving and ADC data may differ. The host FFT comparison still compares 1,250 synthetic frames to the original full-transform reference; its observed maximum feature differences were approximately $4.77\times10^{-6}$ (250 frames) and $7.15\times10^{-6}$ (1,000 additional frames), not a new improvement in numerical accuracy. No on-device speedup or detection-accuracy improvement is claimed for V21.

The embedded dashboard generator copies the HTML text into a C++ raw string with a fixed delimiter and a leading newline. It does not change model parameters, numerical telemetry or its JavaScript computations. Release SHA-256 digests in the refactor manifest check source identity; they are development-time checks and do not replace the firmware's existing model integrity checks.


## 22. Passive tonal shifts and acoustic envelope cues

For the positive FFT powers $P_k$, select the maximum interior bin $k$; require $(P_{k-1}+P_k+P_{k+1})/\sum P_j\ge0.65$ and both neighboring powers positive. For $a=\ln P_{k-1}$, $b=\ln P_k$, $c=\ln P_{k+1}$, estimate the log-parabolic vertex $\delta=\tfrac12(a-c)/(a-2b+c)$, clipped to $[-0.5,0.5]$, with denominator below $-10^{-6}$. The tone estimate is $\hat f=(k+\delta)f_s/N$. It interpolates the spectrum, not a change to the physical 31.25 Hz FFT bin spacing; accuracy depends on window, noise and tone isolation. Neighboring powers may arise from multiple sources. At edge peaks, no tone estimate or concentration is reported beyond the zero-valued concentration field.

Eight hop intervals equal $\Delta t=8H_{hop}/f_s=0.128$ s. For accepted consecutive tonal estimates, $\Delta f=\hat f_t-\hat f_{t-8}$ and slope $\Delta f/\Delta t$. The result is held until the next complete interval or reset. A jump greater than two bin widths resets continuity. Physical Doppler shifts describe a change in observed frequency due to relative motion of source and observer; a measured shift alone cannot identify that cause without independent source knowledge. No velocity or range estimator is implemented.

Relative level change is $20(\log_{10}r_t-\log_{10}r_{t-1})$, where $r_t$ is RMS in ADC counts. Crest is the already computed peak/RMS-like feature (RMS denominator floored at 1). Let $e_i=\ln r_i$ for the last $L=32$ usable frames, $\bar e=\sum e_i/L$, $v=\sum(e_i-\bar e)^2/L$. Envelope variation is $20\sqrt v/\ln10$ dB. It measures variability, not a verified amplitude-modulation frequency.

When $v>10^{-4}$, calculate $C_l=\sum_{i=0}^{L-l-1}u_i u_{i+l}/\sqrt{\sum u_i^2\sum u_{i+l}^2}$ with $u_i=e_i-\bar e$ and each denominator sum over its corresponding overlap. The repetition cue is $\max(0,\max_{l=4,\ldots,16} C_l)$, capped at 1; skip zero-denominator lags. This is a bounded lag-correlation statistic, not a confidence score, and trends or coincidental repeated fluctuations can raise it. Constant envelopes have undefined repetition. It does not distinguish an acoustic reflection from modulation or other recurring changes. Active sonar and room impulse response measurement require a known transmitted reference and a validated receiving setup; neither is implemented. These cues do not enter the trained 15-vector, primary anomaly score, calibration, adaptation gates or persistent storage.


## 23. Model library invariants and historical comparability

Let the ordered fitted library be $\mathcal{M}=(M_1,\ldots,M_n)$, $1\le n\le4$. Replacement at index $j$ produces $(M_1,\ldots,M_{j-1},M^*,M_{j+1},\ldots,M_n)$, with the same count and a different model byte representation from every current member. Deletion is restricted to $j=n$ and $n>1$, yielding $(M_1,\ldots,M_{n-1})$. All other fitted members remain unchanged. The guard checks boot ID, revision and FNV-1a model hash (Section 17), which are integrity/concurrency cues rather than cryptographic authentication.

A recorded deviation $S(x;M_j)$ depends on the fitted normalization and model; in general $S(x;M_j)\ne S(x;M^*)$. A historical mean or EMA is therefore not guaranteed comparable after replacement or slot reuse. V23 resets all condition accumulators, minute records and persistent hour/day checkpoints before a destructive edit, rather than relabeling historical scores. It invalidates evaluation without rewriting completed confusion counts. Anomaly event records retain their historical slot number, which alone is not a permanent model identifier. The four detector equations, score fusion, acoustic cue mathematics and trained feature dimension remain unchanged. No accuracy improvement is claimed from lifecycle management alone.


## 24. Browser-sampled telemetry and detector correlation

For two detector series with pairwise valid observations $(x_i,y_i)$, define their paired means $\bar x,\bar y$ and Pearson coefficient

$$r=\frac{\sum_i(x_i-\bar x)(y_i-\bar y)}{\sqrt{\sum_i(x_i-\bar x)^2\sum_i(y_i-\bar y)^2}}.$$

`analyticsPearson()` requires at least eight pairs and both centered sums of squares above $10^{-12}$, otherwise the coefficient is unavailable. Finite results are clipped to [-1,1] to protect against roundoff. Different pairs may have different sample counts because readiness differs by detector. Comparisons are scoped to the current boot, profile slot and sensitivity threshold. A library hash-list change clears the browser history when observed by the existing polling loop; this is not an exact per-frame identity guarantee. The coefficient is not a test of statistical significance or independent evidence; overlapping frames and browser polling create serial dependence. No trained feature, detector fusion or alarm decision changes in V24.

The analytics explorer selects browser observations with $0\le t_{now}-t_i\le W$ for $W\in\{30,60,120\}$ seconds, subject to the 600-entry history cap. Frequency-band shares are scaled by 100 for display and CSV. Invalid and unready data are excluded from numerical comparisons and represented as blank fields. The browser timestamp is not an acoustic onset timestamp.


## 25. Observed harmonic bands and frequency variation

Let $P_k$ be the positive FFT bin power and $T=\sum_{k=1}^{255}P_k>0$. The bin spacing is $\Delta f=31.25$ Hz. An observed candidate peak $k\in[4,64]$ must be a local maximum ($P_k>P_{k-1}$, $P_k\ge P_{k+1}$), with three-bin power share at least 0.06. Let $u=k+\delta$ using Section 22's bounded log-parabolic interpolation, with zero offset if unavailable. Require $4\le u\le64$. The candidate frequency is $f_0=u\Delta f$.

For harmonic index $h=1,\ldots,6$, set $m_h=\lfloor hu+0.5\rfloor$. Consider only windows fully within bins 1–255. The share $q_h=(P_{m_h-1}+P_{m_h}+P_{m_h+1})/T$ is retained only if it is at least 0.01 and its maximum is a local peak. Otherwise $q_h=0$. Windows do not overlap because $u\ge4$. Coverage $C=\sum_h q_h$ must be at least 0.65 and $q_1\ge0.06$. Scan in ascending candidate order; replace the best accepted candidate only if its coverage increases by more than 0.02. This deterministic heuristic prefers lower candidates on near ties, without inferring an unobserved fundamental. Coverage is clipped above at 1 for rounding.

The band/residual ratio is $B=10\log_{10}[C/\max(10^{-6},1-C)]$ dB (at most 60 dB). This is not a true harmonic-to-noise ratio: the residual includes unmodeled harmonics, unrelated signals, leakage and noise. The harmonic bands themselves can also contain noise. The number of retained bands is $\sum_h \mathbf{1}[q_h>0]$.

For retained overtones $h\ge2$, let $\hat u_h$ be their local maximum with the same bounded interpolation. The relative overtone deviation in percent is

$$D=100\frac{\sum_{h\ge2}q_h |\hat u_h-hu|/(hu)}{\sum_{h\ge2}q_h}.$$

It is undefined without an accepted overtone. This is a local detuning descriptor, not a physical inharmonicity coefficient; resolution, leakage and source overlap limit accuracy. For the last eight consecutive accepted candidate estimates $f_i$, compute $\bar f=\sum_i f_i/8$ and frequency variation $V=100\sqrt{\sum_i(f_i-\bar f)^2/8}/\bar f$. The nominal coverage is eight hop slots (128 ms; 112 ms between first and last frame centers). Reset the buffer on missing/invalid input or a jump exceeding two bin widths. These are observational descriptors, not confidence probabilities; they do not enter model features or alarm score.

## 26. Normalized harmonic shape, order and signed detuning

Use the accepted V25 candidate and six matched shares $q_h$; missing bands have $q_h=0$. Define $S=\sum_{h=1}^6 q_h>0$ (before coverage clamping) and normalized shape $a_h=q_h/S$. Then $\sum_h a_h=1$. The dominant harmonic is $h^*=\operatorname{argmax}_h q_h$ (lowest index on ties). The overtone fraction is $100(1-a_1)$ percent and the centroid order is $\sum_h h a_h$ in harmonic-index units, not Hz.

For matched overtone $h>1$, let $u$ be the interpolated candidate in bins and $v_h$ the interpolated peak in its accepted window. Signed detuning is $d_h=100(v_h-hu)/(hu)$ percent. H1 is defined as zero; unmatched bands are undefined and represented by readiness plus the share mask. V25 deviation is equivalently $\sum_{h>1}q_h|d_h|/\sum_{h>1}q_h$ over accepted overtones. Moving detuning computation after winner selection preserves candidate selection; floating-point rounding may differ slightly.

For consecutive accepted frames with candidate difference at most two bins (62.5 Hz), the shape-change descriptor is $D_t=50\sum_h |a_{h,t}-a_{h,t-1}|$ percent. It is total variation distance scaled to 0–100. It is invariant to uniform positive scaling of the whole spectrum when candidate and band acceptance are unchanged. A missing candidate, gap or jump invalidates the comparison; one new usable frame initializes it. D is not a learned anomaly score, confidence or physical fault label. The eight-frame frequency stability is unchanged.

Example: shares (0.20, 0.45, 0.15, 0.10, 0, 0) sum to 0.90. Dominant order is H2, overtone fraction 77.78%, centroid order 2.1667. Moving 0.10 share from H2 to H1 with the same total matched power yields D = 11.11%. Pure tones can yield H1 only; residual or overlapping sources can confound interpretation.

The packed real FFT power calculation is unchanged mathematically. Each conjugate pair is evaluated before overwriting real workspace, allowing reuse without changing learned feature definitions. Shared validation and telemetry gating do not alter the MFCC/level/crest pipeline. Host dense-reference comparison verifies numerical equivalence within existing tolerances, not exact equality with every target compiler.

## V27 — Ordered acoustic morphology rules

For usable spectral/effects views, let $E$ be normalized spectral entropy, $C$ dominant three-bin power concentration, $F$ normalized spectral flux, $K$ crest factor, $D$ relative level change in dB, $M$ envelope standard deviation in dB, $R$ maximum positive envelope correlation, $H$ harmonic coverage and $O$ overtone fraction in percent. All gated descriptors require their V26 readiness flags; harmonic order count is $q$. Apply the first true rule in this order:

| Code | Rule |
|---|---|
| 4 transient | $(K\ge4\ \text{ and }\ F\ge0.35)$ or $|D|\ge8$ |
| 5 modulated/repeating | $M\ge2$ and $R\ge0.65$ |
| 2 harmonic | valid harmonic candidate, $q\ge2$, $H\ge0.65$, $O\ge20$ |
| 1 tonal | $C\ge0.65$ |
| 3 broadband | $E\ge0.80$ and $C\le0.25$ |
| 6 mixed | all earlier rules false |

Code 0 denotes unavailable, including sustained candidates with fewer than four successive matching frames. A transient is immediately published; other labels are only published when the saturated matching-run count reaches four. Each hop is 16 ms; these are overlapping frames, not independent observations. The classifier is a deterministic heuristic, with no calibrated confidence, statistical generalization claim or source/fault prediction. Quiet/clipped/nonfinite/invalid input resets candidate and streak. The training feature vector and score equations are untouched.

For browser observations in the chosen window, let $n_k$ count valid ready samples of class $k$ and $n=\sum_{k=1}^6n_k$. The displayed share is $100n_k/n$ if $n>0$, otherwise unavailable. No interpolation across missing data and no weighting by poll interval. These are counts of polls, not occupancy time or independent trials.

For selective migration of slot $i$, retain the subsequence of completed records $r$ with $r.profile\ne i$ in original chronological order. Preserve unaffected per-profile accumulations, model hashes and summaries; zero the selected identity and its accumulations. Because $S(x;M_i)$ may differ after replacement, the old score history is not relabeled or numerically transformed. An incomplete live minute is discarded on interruption. The model-store checksum and long-store checksum remain unchanged in format.

## V28 — Arithmetic preservation across translation units

V28 does not introduce a new feature, training objective, detector threshold, classifier rule or observation aggregation equation. The separate temporal, predictor, recurrent, multiscale and drift/calibration modules implement the same equations defined above. Configuration values and the stored model ABI remain fixed. The deterministic V27/V28 host comparison produced identical fitted model and multiscale bytes and identical 512-frame score/alarm/profile/pattern/harmonic traces for its synthetic scenario. This supports equivalence for that scenario, not mathematical proof over all inputs, target compiler equivalence or evidence of improved classification accuracy.


## V29 — Hardware-free replay and preserved arithmetic

The learned feature vector still has 15 entries; the source dimension `F` is now `FEATURE_DIM`, and the alarm flag is `alarmActive`. Mathematical symbols, equations, thresholds, pattern rules and persistence layouts are unchanged. The V28/V29 host comparison is byte-identical for its synthetic training and 512-frame trace and fitted outputs; this is evidence for that scenario, not equivalence over every possible compiler or signal.

For optional WAV replay, a signed 16-bit PCM sample $x$ is converted to a simulated 12-bit ADC code $a=\mathrm{clip}_{[0,4095]}(\mathrm{round}(2048+gx/16))$, where $g$ is the fixed replay gain (default 1). The actual firmware then subtracts the frame mean, applies the existing 512-sample window, and uses the same 256-sample hop and detector algorithms. The conversion does not model microphone response, ADC nonlinearity or acoustic SPL. The harness stops training after 1,200 accepted windows and pauses adaptation for monitoring. For packet $i$ with cumulative sample count $s_i$, CSV time is $\lfloor1000s_i/16000\rfloor$ ms. A packet without a new frame or a valid/readiness flag does not supply a numeric score or unavailable descriptor. Valid alarm-frame counts are not event counts, recall or false-positive rates without independent labels.
