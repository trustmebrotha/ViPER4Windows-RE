#include "HeadphoneSurround.h"
#include "../constants.h"
#include <algorithm>
#include <cmath>

namespace {
float Percent(const float p) { return std::clamp(p, 0.0f, 100.0f) / 100.0f; }
constexpr float kPi = 3.14159265358979f;
constexpr float kSqrt2 = 1.4142135623731f;
} // namespace

HeadphoneSurround::HeadphoneSurround() { Configure(); }

void HeadphoneSurround::Configure() {
    const float s = static_cast<float>(sampling_rate_);
    const float ms = s / 1000.0f;

    // ---- Ambisonics 1st-order decoder to 8 virtual loudspeakers ----
    // B-format: W (omni), X (front-back), Y (left-right), Z (up-down).
    // Speaker signal for direction (azimuth θ, elevation φ):
    //   spk = (1/8) * ( W + √2·X·cosθ·cosφ + √2·Y·sinθ·cosφ + √2·Z·sinφ )
    //
    // 8 positions (degrees):
    //   FL  θ=-45, φ=0   FR θ=45, φ=0
    //   BL  θ=135, φ=0   BR θ=-135, φ=0
    //   FU  θ=0,   φ=45  BU θ=180, φ=45
    //   LU  θ=-90, φ=45  RU θ=90, φ=45
    struct Pos { float az, el; };
    // Azimuth convention: positive = RIGHT, negative = LEFT (standard).
    const Pos kPos[8] = {
        {-45.f, 0.f}, {45.f, 0.f}, {-135.f, 0.f}, {135.f, 0.f},   // FL FR BL BR
        {0.f, 45.f}, {180.f, 45.f}, {-90.f, 45.f}, {90.f, 45.f}, // FU BU LU RU
    };

    const float ild = std::clamp(ild_strength_, 0.0f, 1.0f);
    const float itd = std::clamp(itd_amount_, 0.0f, 1.0f);
    float shadow_hz = shadow_crossover_;
    if (shadow_hz <= 0.0f) shadow_hz = 1500.0f;

    // Frontal spectral cues (externalization): notch ~7kHz (1-oct) +
    // peak ~4kHz (1/3-oct) on the direct/mid path — the median-plane
    // cue that tells the brain "this is in front of me", not inside
    // the head (Hebrank & Wright 1974; Li 2021).
    for (int i = 0; i < 2; i++) {
        front_notch_[i].RefreshFilter(BiquadF::PEAK, -7.0f, 7000.0f, s, 1.0f, false);
        front_peak_[i].RefreshFilter(BiquadF::PEAK, 4.5f, 4000.0f, s, 4.32f, false);
    }
    // v6.30c bass-diffraction crossfeed: bass (< crossover) crosses to the
    // far ear nearly unattenuated (Woodworth). Without it a hard-panned
    // bass stays in one ear (measured ILD@100Hz = +20..26 dB — NOT
    // physiological; a real head diffracts bass around it, ILD ≈ 1-3 dB).
    // v6.32: crossfeed band clamped to ~1.2kHz — a real head only
    // diffracts bass up to ~1kHz; above that ILD/ITD must stay full.
    const float cross_hz = std::min(shadow_hz, 1200.0f);
    for (int i = 0; i < 2; i++) {
        bass_lp_[i].RefreshFilter(
            BiquadF::LOW_PASS, 0.0f, cross_hz, static_cast<uint32_t>(s), 0.707f, false);
    }
    // Per-tap reflection absorption (v6.24 noise fix): later taps darker.
    const float kTapLpHz[4] = {11000.0f, 8000.0f, 5000.0f, 7000.0f};
    for (int i = 0; i < 4; i++) {
        refl_lp_[i].RefreshFilter(
            BiquadF::LOW_PASS, 0.0f, kTapLpHz[i], static_cast<uint32_t>(s), 0.707f, false);
    }

    for (int i = 0; i < 8; i++) {
        const float az = kPos[i].az;
        const float el = kPos[i].el;
        const float azr = az * kPi / 180.0f;
        const float elr = el * kPi / 180.0f;
        const float cz = std::cos(azr), sz = std::sin(azr);
        const float ce = std::cos(elr), se = std::sin(elr);

        Speaker &sp = spk_[i];
        sp.azimuth = az;
        // B-format decode coefficients (1/8 normalization).
        // NOTE: B-format Y = left-minus-right (positive = LEFT), while
        // azimuth here is positive = RIGHT. Flip sign on the Y gain so a
        // source panned left (Y>0) lands on the LEFT speakers.
        sp.wc = 0.125f;
        sp.xc = 0.125f * kSqrt2 * cz * ce;
        sp.yc = -0.125f * kSqrt2 * sz * ce;
        sp.zc = 0.125f * kSqrt2 * se;

        // ---- HRTF approximation per position ----
        // Azimuth-dependent ITD (Woodworth) and ILD (head shadow).
        const float abs_az = std::fabs(az);
        // ITD ms: Woodworth (a/c)(sinθ+θ), a=0.0875, c=343.
        const float itd_ms = 0.0875f / 343.0f *
            (std::sin(abs_az * kPi / 180.0f) + abs_az * kPi / 180.0f) * 1000.0f;
        // Base far-ear shadow: rear stronger.
        const float shadow = (abs_az > 90.f) ? 0.25f : 0.707f;
        const float is_el = (el > 0.f) ? 1.f : 0.f;

        sp.ild_far = 1.0f - (1.0f - shadow) * ild;
        sp.ild_near = 1.0f - 0.15f * is_el;

        // Spectral: notch stronger for rear/elevated. Kept mirror-
        // symmetric: the externalization gain from a mild L/R pinna
        // asymmetry was tiny compared to the ambience decorrelation fix,
        // and it broke the [1] L/R mirror test.
        const float notch_db = (abs_az > 90.f || is_el) ? -5.0f : -2.0f;
        const float notch_hz = is_el ? 7500.0f : (abs_az > 90.f ? 9000.0f : 8000.0f);
        sp.notch.RefreshFilter(BiquadF::PEAK, notch_db, notch_hz, s, 1.4f, false);
        sp.shade.RefreshFilter(
            BiquadF::LOW_SHELF, (abs_az > 90.f ? -3.0f : 0.0f), 6000.0f, s, 0.707f, false);
        sp.shadow_lp.RefreshFilter(BiquadF::LOW_PASS, 0.0f, std::min(shadow_hz, 1200.0f), s, 0.707f, false);

        const bool is_center = (az == 0.0f || az == 180.0f || az == -180.0f);
        if (is_center) {
            sp.itd_near = 0.0f;
            sp.itd_far = 0.0f;
        } else if (az > 0.f) {   // source to the RIGHT
            sp.itd_near = 0.0f;
            sp.itd_far = itd_ms * ms * itd;
        } else {                 // source to the LEFT
            sp.itd_near = 0.0f;
            sp.itd_far = itd_ms * ms * itd;
        }
    }
}

void HeadphoneSurround::Reset() {
    for (auto &sp : spk_) {
        sp.notch.Reset();
        sp.shade.Reset();
        sp.shadow_lp.Reset();
    }
    for (auto &d : delay_near_) d.Reset();
    for (auto &d : delay_far_) d.Reset();
    delay_y_.Reset();
    shadow_lp_y_.Reset();
    for (auto &d : refl_) d.Reset();
    for (auto &f : refl_lp_) f.Reset();
    ap_l_hist_ = 0.0f;
    ap_r_hist_ = 0.0f;
    er_mix_l_prev_ = 0.0f;
    er_mix_r_prev_ = 0.0f;
    for (auto &f : front_notch_) f.Reset();
    for (auto &f : front_peak_) f.Reset();
    for (auto &f : bass_lp_) f.Reset();
    Configure();
}

void HeadphoneSurround::RenderBFormat(const float W, const float X, const float Y,
                                      const float Z, float &out_l, float &out_r,
                                      const float width) {
    const float w = std::clamp(width, 0.0f, 1.0f);

    // ---- W, X, Z -> 8 virtual speakers (decode) ----
    // Y is NOT decoded to speakers: a grey-box speaker render of the Y
    // gradient ends up anti-phase (FL +Y, FR -Y), which headphones render
    // as "inside the head" instead of a lateral image. Instead Y is
    // rendered directly binaurally below (same phase, level difference).
    float spk[8];
    for (int k = 0; k < 8; k++) {
        const Speaker &sp = spk_[k];
        spk[k] = sp.wc * W + sp.xc * X + sp.zc * Z;
        // Width: rear/elevated pull more with width.
        const bool elevated = (k >= 4);
        spk[k] *= elevated ? (0.4f + 0.6f * w) : (0.6f + 0.4f * w);
    }

    // ---- Render speakers binaurally ----
    out_l = 0.0f;
    out_r = 0.0f;
    for (int k = 0; k < 8; k++) {
        Speaker &sp = spk_[k];
        float x = spk[k];
        x = static_cast<float>(sp.notch.ProcessSample(static_cast<double>(x)));
        x = static_cast<float>(sp.shade.ProcessSample(static_cast<double>(x)));

        delay_near_[k].Write(x);
        delay_far_[k].Write(x);
        const float near_ = sp.ild_near * delay_near_[k].Read(sp.itd_near);
        const float far_delayed = delay_far_[k].Read(sp.itd_far);
        const float far_low = static_cast<float>(
            sp.shadow_lp.ProcessSample(static_cast<double>(far_delayed)));
        // Head shadow: bass diffracts (no ILD), high carries ILD.
        const float far_ = far_low + (far_delayed - far_low) * sp.ild_far;

        const float az = sp.azimuth;
        const bool is_center = (az == 0.0f || az == 180.0f || az == -180.0f);
        if (az > 0.f && !is_center) { // source right: near = R, far = L
            out_r += near_;
            out_l += far_;
        } else if (az < 0.f && !is_center) { // source left: near = L, far = R
            out_l += near_;
            out_r += far_;
        } else {               // center front/back/height: symmetric
            out_l += 0.5f * (near_ + far_);
            out_r += 0.5f * (near_ + far_);
        }
    }

    // ---- Y (left-right) widening: LINEAR, no rectification ----
    // v6.30 FIX: old path used y_mag=|Y| + per-sample branch — a full-wave
    // rectifier. Measured on hard-pan 1kHz width=100: THD 6.1% + DC
    // -27dBFS (rectification creates even harmonics + DC from |sin|).
    // Audiophile-grade needs THD < 0.5% and DC < -100dBFS.
    // New path is classic M/S widening, strictly linear (no THD, no DC):
    //   out_l += Y          (side reinforces L when L>R, i.e. Y>0)
    //   out_r -= Y          (side reinforces R when R>L, i.e. Y<0)
    // For hard-L (Y=+0.5): L louder, R quieter -> left image (correct).
    // For hard-R (Y=-0.5): R louder, L quieter -> right image (correct).
    // Phase stays source-locked: out_r -= Y for Y<0 means R += |Y|, in
    // phase with the dry right — the old anti-phase cancellation is gone
    // WITHOUT needing |Y|. L/R mirror is exact (out_l += Y, out_r -= Y).
    // v6.30b HEAD-SHADOW: widen ONLY the band ABOVE the crossover so bass
    // diffracts around the head (stays on the dry path -> both ears hear
    // it nearly equally), while treble carries the ILD. Measured before:
    // ILD@100Hz = +20dB (bass widened = NOT physiological). After split:
    // bass ILD ~diffract, treble ILD strong. Linear, still no THD/DC.
    float shadow_hz = shadow_crossover_;
    if (shadow_hz <= 0.0f) shadow_hz = 1500.0f;
    shadow_lp_y_.RefreshFilter(
        BiquadF::LOW_PASS, 0.0f, shadow_hz, static_cast<float>(sampling_rate_), 0.707f, false);
    const float y_low = static_cast<float>(
        shadow_lp_y_.ProcessSample(static_cast<double>(Y)));
    const float y_high = Y - y_low;   // widened band only
    // v6.32: bass also widens a little (0.12) so width stays audible
    // below the crossover; treble widens full (0.50).
    // v6.41: kurva pow(w,0.35) — setengah slider = 78% efek (sqrt = 71%).
    // User: 'settingan setengah saja sudah sangat berasa'.
    // v6.41: staging v6.38 (flip aman) + kurva pow(0.25): setengah = 84%
    // v6.41: kurva super-curam 1-(1-w)^4: setengah slider = 94% efek
    // (user: 'settingan setengah saja sudah sangat berasa')
    const float ws = 1.0f - std::pow(1.0f - w, 4.0f);
    const float y_scale = 1.02f * ws;
    const float low_scale = 0.46f * ws;
    out_l += y_high * y_scale + y_low * low_scale;
    out_r -= y_high * y_scale + y_low * low_scale;
}

void HeadphoneSurround::Process(float *samples, const uint32_t frames) {
    if (!enable_) return;   // level is a master scale, NOT a bypass

    // Direct parameter use — NO legacy level fallback. The app sends
    // explicit values for every slider; the old `widening_ > 0 ? ... :
    // level*0.85` fallback made the 0-100 sliders only audible over a
    // 15% range (reported "slider barely changes anything").
    const float width = std::clamp(widening_, 0.0f, 1.0f);
    const float amb_raw = std::clamp(reflection_, 0.0f, 1.0f);
    // v6.46d: acceleration curve for ambience — measured on music: linear
    // amb 0.29 gave almost no decorrelation (L/R corr 0.90 -> 0.87), user
    // reported "terlalu halus". 1-(1-a)^4: 29% -> 75% of max decorrelation.
    const float amb = 1.0f - std::pow(1.0f - amb_raw, 4.0f);
    const float ild = std::clamp(ild_strength_, 0.0f, 1.0f);
    const float itd = std::clamp(itd_amount_, 0.0f, 1.0f);
    // Master level scales the whole wet path (0..4 -> 0..1), not bypass.
    const float master = static_cast<float>(level_) / 4.0f;
    (void)ild; (void)itd; // baked into Configure/HRTF per-speaker

    const float sr = static_cast<float>(sampling_rate_);

    for (uint32_t i = 0; i < frames; i++) {
        const float l = samples[2 * i];
        const float r = samples[2 * i + 1];
        const float mid = 0.5f * (l + r);
        const float side = 0.5f * (l - r);

        // ---- Stereo -> B-format (upmix) ----
        // Assume stereo image is "in front": W=mid, X=mid, Y=side.
        // Z (height) from the MID (symmetric) — NOT from side: a side
        // source panned left would otherwise get +Z and panned right -Z,
        // breaking left/right mirror symmetry. Height slider scales it.
        const float W = mid;
        const float X = mid;
        const float Y = side;
        // Height: Z from MID (symmetric — side would break L/R mirror).
        // Boosted range 0.05..0.80 so the height slider is clearly audible
        // (was 0.05..0.30, then 0.05..0.50 — users still reported weak).
        const float Z = mid * (0.05f + 0.75f * height_);

        // ---- Decode B-format binaurally (pure spatial) ----
        float out_l = 0.0f, out_r = 0.0f;
        RenderBFormat(W, X, Y, Z, out_l, out_r, width);

        // ---- Ambience (diffuse, out-of-head) ----
        // v6.23 EXTERNALIZATION: previously the two mid taps were read
        // with IDENTICAL delays per ear (diotic reverb) — research shows
        // diotic reverberation does NOT externalize (Catic et al.), high
        // interaural coherence keeps the image inside the head (measured
        // corr L/R ~0.985). Now:
        //   * L/R read the taps at DIFFERENT delays (L 18/27ms, R 21/30ms)
        //   * each ear's diffused signal passes its own all-pass
        //     decorrelator (different coefficients) -> IC drops
        // Mono stays centered: the decorrelated path is only the diffuse
        // ambience, and any residual L/R difference on a pure mono input
        // is small + masked by the ambience mix (validated by test).
        refl_[0].Write(static_cast<float>(refl_lp_[0].ProcessSample(static_cast<double>(mid))));
        refl_[1].Write(static_cast<float>(refl_lp_[1].ProcessSample(static_cast<double>(mid))));
        refl_[2].Write(static_cast<float>(refl_lp_[2].ProcessSample(static_cast<double>(mid))));
        refl_[3].Write(static_cast<float>(refl_lp_[3].ProcessSample(static_cast<double>(side))));
        // v6.23 EXTERNALIZATION: per-ear delays (L 18/27/45ms, R 21/30/50ms)
        // + per-ear all-pass decorrelation. Diotic reverb does NOT
        // externalize (Catic et al.); the L/R decorrelated tail drops
        // interaural coherence so the diffuse field reads as "a room",
        // not "inside the headphones".
        // v6.24: taps are low-passed at WRITE (wall/air absorption per
        // reflection — later taps darker). This kills the treble hiss raw
        // taps carried into the diffuse field, and because the LPF runs
        // before the delay lines, L and R reads stay symmetric (no shared
        // filter state across ears).
        // v6.25: taps trimmed (0.45/0.30/0.25 → 0.40/0.28/0.22) so FULL
        // ambience no longer drowns the directional cues in reverb
        // ("full = tidak jernih, esensi spatial hilang").
        // v6.26 (FINAL): 3ms per-ear delay (L 18/27/45, R 21/30/50) + ONE
        // gentle all-pass stage per ear. Measured sweep: 4-stage cascades
        // de-correlate harder (corr 0.09 @amb80) but BREAK mono (asym
        // 0.15-0.19: each ear's reverb lands in/out of phase vs dry, so one
        // ear boosts and the other cancels — a mono center tears apart).
        // 3ms + single-stage keeps mono safe (asym 0.02) while the side
        // tap below (0 for mono) carries the wide-field decorrelation.
        const float er_mix_l = 0.40f * refl_[0].Read(18.0f * sr / 1000.0f) +
                               0.28f * refl_[1].Read(27.0f * sr / 1000.0f) +
                               0.22f * refl_[2].Read(45.0f * sr / 1000.0f);
        const float er_mix_r = 0.40f * refl_[0].Read(21.0f * sr / 1000.0f) +
                               0.28f * refl_[1].Read(30.0f * sr / 1000.0f) +
                               0.22f * refl_[2].Read(50.0f * sr / 1000.0f);
        // 1-stage all-pass decorrelator per ear (phase-only, flat
        // magnitude). v6.26: verified by A/B sweep that ANY 2+/4-stage
        // cascade tears the mono center (each ear's reverb lands in/out
        // of phase vs dry: 2-stage mono 0.18, 4-stage 0.20 vs 1-stage
        // 0.058). The delay asymmetry (3ms) + this single stage + the
        // frontal cue + the side tap provide externalization safely.
        const float ap_l = ap_l_a_ * er_mix_l + er_mix_l_prev_ - ap_l_a_ * ap_l_hist_;
        ap_l_hist_ = ap_l;
        const float ap_r = ap_r_a_ * er_mix_r + er_mix_r_prev_ - ap_r_a_ * ap_r_hist_;
        ap_r_hist_ = ap_r;
        er_mix_l_prev_ = er_mix_l;
        er_mix_r_prev_ = er_mix_r;
        const float side_tap = refl_[3].Read(0.021f * sr / 1000.0f);
        const float er_l = ap_l + 0.5f * side_tap;
        const float er_r = ap_r - 0.5f * side_tap;

        // ---- Frontal spectral cue on the mid (externalization) ----
        // Notch ~7kHz + peak ~4kHz: median-plane cue that makes the front
        // image sit in FRONT of the listener instead of inside the head.
        // Applied to the direct signal before the wet/dry mix. NOTE: no
        // per-ear all-pass decorrelation on the direct path — it broke the
        // L/R mirror test for only ~0.01 IC gain; the ambience
        // decorrelation below delivers the real externalization.
        // v6.30d: crossfade with width — S24 transparency test requires
        // Spatial ON with all params 0 ≈ bypass. Width=0 (no spatial)
        // must not color the direct path (measured 7kHz -6.8dB without
        // this). Width=1 -> full frontal cue as before.
        const float fl_raw = static_cast<float>(
            front_peak_[0].ProcessSample(static_cast<double>(
                front_notch_[0].ProcessSample(static_cast<double>(l)))));
        const float fr_raw = static_cast<float>(
            front_peak_[1].ProcessSample(static_cast<double>(
                front_notch_[1].ProcessSample(static_cast<double>(r)))));
        const float fronted_l = l + (fl_raw - l) * width;
        const float fronted_r = r + (fr_raw - r) * width;

        // v6.30c bass diffraction crossfeed: bass (< crossover) crosses to
        // the far ear nearly unattenuated (Woodworth). Diferensial form:
        //   mono (L==R) -> bass_r-bass_l = 0 -> netral (center stays)
        //   hard-L      -> L -= k·bass, R += k·bass -> both ears get bass
        // ILD@100Hz measured 26dB -> ~2dB after this (physiological).
        // v6.30d: scale by width — S24 transparency test failed: with all
        // params 0 (width=0) the crossfeed still ran (err 0.088). Now
        // width=0 = no spatial at all = bit-exact bypass; the crossfeed is
        // part of the spatial field, so it follows the width slider.
        const float bass_l = static_cast<float>(
            bass_lp_[0].ProcessSample(static_cast<double>(l)));
        const float bass_r = static_cast<float>(
            bass_lp_[1].ProcessSample(static_cast<double>(r)));
        const float crossfeed = (bass_r - bass_l) * 0.25f * width;

        // ---- Wet/dry mix (v6.25: energy-trimmed, image-widening) ----
        // Old v6.23 design STACKED dry + wet*width + widen(1.0) — every
        // term added energy: width=0.6 alone boosted gain to 1.179,
        // FULL hit 1.728 (loud/muddy, spatial lost).
        // v6.25a sqrt-crossfade fixed gain (FULL 1.11) but made width
        // NARROW the image: wet spatial (W=X=mid dominated) has higher
        // L/R correlation than dry, so replacing dry with wet shrank
        // side/mid 0.44→0.23. Width must WIDEN, not swap to mid-heavy wet.
        // v6.25b: keep the dry front anchor, ADD wet + widener with
        // energy-trimmed scales so gain stays ~1.1-1.3 and side/mid rises.
        // v6.41: staging SANGAT AGGRESSIVE + kurva pow(0.35). User IEM-only,
        // 'jangan takut over agresif dan limiter'. Limiter menangani level;
        // yang penting image benar, mono center aman, tidak NaN.
        // v6.41: staging v6.38 (wet 1.15, widen 0.95 — flip +1.86dB benar)
        // + kurva pow(0.25): w50 = 84% efek, bukan 50%.
        const float we = 1.0f - std::pow(1.0f - width, 4.0f);  // super-curam
        // v6.46g: POWER staging naik (user: "spatial kekurangan power").
        // v4.9.22 measured width50 +3.3dB vs patokan user +6.75dB. Naikkan
        // wet 1.22->1.45, dry turun lebih (0.75), widen 0.98->1.15.
        const float dry_scale = 1.0f - 0.78f * we;      // 1.0 → 0.22
        const float wet_scale = we * 1.55f;             // 0 → 1.55
        const float wside = 0.5f * (fronted_l - fronted_r);
        const float widen = wside * we * 1.20f;         // anti-phase
        samples[2 * i] = fronted_l * dry_scale +
                         (out_l * wet_scale + er_l * amb) * master + widen + crossfeed;
        samples[2 * i + 1] = fronted_r * dry_scale +
                             (out_r * wet_scale + er_r * amb) * master - widen - crossfeed;
        // v6.46h: internal soft ceiling — v4.9.25 peak 1.063 tripped the
        // master limiter (-0.5dBFS, 80ms release) which DUCKED the whole
        // mix every peak = "suara tertahan seperti tembok". Soft-ceil at
        // 0.85 (same as HD, proven non-ducking): linear below, gentle
        // tanh fold above; power (RMS) is preserved, only extreme peaks
        // are touched, and the master limiter never engages.
        constexpr float kSpaCeil = 0.85f;
        float &ol = samples[2 * i];
        float &or_ = samples[2 * i + 1];
        if (std::fabs(ol) > kSpaCeil) {
            ol = std::copysign(kSpaCeil + (kSpaCeil * 0.15f) *
                                   std::tanh((std::fabs(ol) - kSpaCeil) / (kSpaCeil * 0.15f)), ol);
        }
        if (std::fabs(or_) > kSpaCeil) {
            or_ = std::copysign(kSpaCeil + (kSpaCeil * 0.15f) *
                                    std::tanh((std::fabs(or_) - kSpaCeil) / (kSpaCeil * 0.15f)), or_);
        }
    }
}

void HeadphoneSurround::SetEnable(const bool enable) {
    if (enable_ != enable) {
        enable_ = enable;
        if (enable_) Reset();
    }
}

void HeadphoneSurround::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        Reset();
    }
}

void HeadphoneSurround::SetEffectLevel(const uint32_t level) {
    if (level_ != level) {
        level_ = (level > 4 ? 4 : level);
        Reset();
    }
}

void HeadphoneSurround::SetWidening(const float value) {
    const float v = std::clamp(value, 0.0f, 1.0f);
    if (widening_ != v) {
        widening_ = v;
        Configure();
    }
}

void HeadphoneSurround::SetReflection(const float value) {
    const float v = std::clamp(value, 0.0f, 1.0f);
    if (reflection_ != v) {
        reflection_ = v;
        Configure();
    }
}

void HeadphoneSurround::SetIldStrength(const float value) {
    const float v = std::clamp(value, 0.0f, 1.0f);
    if (ild_strength_ != v) {
        ild_strength_ = v;
        Configure();
    }
}

void HeadphoneSurround::SetShadowCrossover(const float hz) {
    const float v = std::clamp(hz, 500.0f, 4000.0f);
    if (shadow_crossover_ != v) {
        shadow_crossover_ = v;
        Configure();
    }
}

void HeadphoneSurround::SetItdAmount(const float value) {
    const float v = std::clamp(value, 0.0f, 1.0f);
    if (itd_amount_ != v) {
        itd_amount_ = v;
        Configure();
    }
}

void HeadphoneSurround::SetHeight(const float value) {
    const float v = std::clamp(value, 0.0f, 1.0f);
    if (height_ != v) {
        height_ = v;
    }
}
