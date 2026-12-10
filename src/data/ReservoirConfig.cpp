#include "ReservoirConfig.h"
#include "MasterLink.h"
#include "Config.h"
#include <Arduino.h>
#include <Preferences.h>
#include <cstring>

namespace {

constexpr const char *NS = PREF_NAMESPACE;

float volumeL_ = 50.0f;
float homoSec_ = 60.0f;
float nutGapSec_ = 3.0f;
float pulseMl_ = 2.0f;
float pulseGapSec_ = 2.0f;
float dosingDelaySec_ = 60.0f;
ReservoirConfig::DosingMode dosingMode_ = ReservoirConfig::DosingMode::Batch;
float autoEcIv_ = 30.0f;
bool autoEc_ = false;
float autoPhIv_ = 30.0f;
bool autoPh_ = false;
float maxStepEc_ = 50.0f; /* % */
float maxStepPh_ = 50.0f;
float dosingConstEc_ = 0.0f; /* 0 = master default / no override */
float dosingConstPh_ = 0.0f;
bool dosingArmed_ = false;
bool autoUiLocked_ = true;
bool consumoDiario_ = false;
bool consumoPh24h_ = false;
bool batchEdit_ = false;
bool pushAutoFlags_ = false;
bool dilAuto_ = false;
char dilDrainMac_[18] = {};
int dilDrainR_ = -1;
char dilFillMac_[18] = {};
int dilFillR_ = -1;
int dilDrainX_[3] = {-1, -1, -1};
int dilFillX_[3] = {-1, -1, -1};
bool pushDilution_ = false;

void copyMac(char *dst, const char *src) {
    if (!dst) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    strncpy(dst, src, 17);
    dst[17] = '\0';
}

float clampf(float v, float lo, float hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

/** NVS legacy ≤1.0 = fracción; >1 = ya %. Snap 10, tope 100. */
float normalizeAggrPct(float raw) {
    float pct = (raw <= 1.0f) ? (raw * 100.0f) : raw;
    pct = clampf(pct, 0.0f, 100.0f);
    const int step = static_cast<int>((pct + 5.0f) / 10.0f) * 10;
    return static_cast<float>(clampf(static_cast<float>(step), 0.0f, 100.0f));
}

void persistAndSync() {
    if (batchEdit_) {
        return;
    }
    ReservoirConfig::save();
    ReservoirConfig::syncToMaster();
}

}  // namespace

void ReservoirConfig::begin() { load(); }

void ReservoirConfig::load() {
    Preferences prefs;
    if (!prefs.begin(NS, true)) {
        return;
    }

    if (prefs.isKey("res_L")) {
        volumeL_ = prefs.getFloat("res_L", 50.0f);
    } else if (prefs.isKey("res_gal")) {
        volumeL_ = prefs.getFloat("res_gal", 50.0f) * 3.785f;
    } else {
        volumeL_ = 50.0f;
    }

    if (prefs.isKey("res_homo_s")) {
        homoSec_ = prefs.getFloat("res_homo_s", 60.0f);
    } else if (prefs.isKey("res_mix")) {
        homoSec_ = prefs.getFloat("res_mix", 5.0f) * 60.0f;
    } else {
        homoSec_ = 60.0f;
    }

    if (prefs.isKey("res_nut_gap_s")) {
        nutGapSec_ = prefs.getFloat("res_nut_gap_s", 3.0f);
    } else if (prefs.isKey("res_delay")) {
        nutGapSec_ = prefs.getFloat("res_delay", 3.0f);
        if (nutGapSec_ > 60.0f) {
            nutGapSec_ = 3.0f;
        }
    } else {
        nutGapSec_ = 3.0f;
    }

    pulseMl_ = prefs.getFloat("res_pulse_ml", 2.0f);
    pulseGapSec_ = prefs.getFloat("res_pulse_gap_s", 2.0f);
    dosingDelaySec_ = prefs.getFloat("res_dose_delay_s", 60.0f);
    dosingMode_ = static_cast<DosingMode>(prefs.getUChar("res_dose_mode", 0));
    if (dosingMode_ > DosingMode::Recirculating) {
        dosingMode_ = DosingMode::Batch;
    }
    autoEcIv_ = prefs.getFloat("res_ec_iv_s", 30.0f);
    autoEc_ = prefs.getBool("res_auto_ec", false);
    autoPhIv_ = prefs.getFloat("res_ph_iv_s", 30.0f);
    autoPh_ = prefs.getBool("res_auto_ph", false);
    maxStepEc_ = normalizeAggrPct(prefs.getFloat("res_max_step_ec", 50.0f));
    maxStepPh_ = normalizeAggrPct(prefs.getFloat("res_max_step_ph", 50.0f));
    dosingConstEc_ = prefs.getFloat("res_const_ec", 0.0f);
    dosingConstPh_ = prefs.getFloat("res_const_ph", 0.0f);
    dosingArmed_ = prefs.getBool("res_dosing_arm", false);
    autoUiLocked_ = prefs.getBool("res_ui_lock", true);
    consumoDiario_ = prefs.getBool("res_cons_dia", false);
    consumoPh24h_ = prefs.getBool("res_cons_ph", false);
    prefs.end();
}

void ReservoirConfig::save() {
    Preferences prefs;
    if (!prefs.begin(NS, false)) {
        return;
    }
    prefs.putFloat("res_L", volumeL_);
    prefs.putFloat("res_homo_s", homoSec_);
    prefs.putFloat("res_nut_gap_s", nutGapSec_);
    prefs.putFloat("res_pulse_ml", pulseMl_);
    prefs.putFloat("res_pulse_gap_s", pulseGapSec_);
    prefs.putFloat("res_dose_delay_s", dosingDelaySec_);
    prefs.putUChar("res_dose_mode", static_cast<uint8_t>(dosingMode_));
    prefs.putFloat("res_ec_iv_s", autoEcIv_);
    prefs.putBool("res_auto_ec", autoEc_);
    prefs.putFloat("res_ph_iv_s", autoPhIv_);
    prefs.putBool("res_auto_ph", autoPh_);
    prefs.putFloat("res_max_step_ec", maxStepEc_);
    prefs.putFloat("res_max_step_ph", maxStepPh_);
    prefs.putFloat("res_const_ec", dosingConstEc_);
    prefs.putFloat("res_const_ph", dosingConstPh_);
    prefs.putBool("res_dosing_arm", dosingArmed_);
    prefs.putBool("res_ui_lock", autoUiLocked_);
    prefs.putBool("res_cons_dia", consumoDiario_);
    prefs.putBool("res_cons_ph", consumoPh24h_);
    prefs.end();
}

void ReservoirConfig::syncToMaster() { MasterLink::sendLoopControl(); }

void ReservoirConfig::beginBatch() { batchEdit_ = true; }

void ReservoirConfig::endBatch(bool commit) {
    batchEdit_ = false;
    if (commit) {
        save();
        syncToMaster();
    } else {
        pushAutoFlags_ = false;
        load();
    }
}

float ReservoirConfig::volumeL() { return volumeL_; }
float ReservoirConfig::homoSec() { return homoSec_; }
float ReservoirConfig::nutrientGapSec() { return nutGapSec_; }
float ReservoirConfig::pulseMl() { return pulseMl_; }
float ReservoirConfig::pulseGapSec() { return pulseGapSec_; }
float ReservoirConfig::dosingDelaySec() { return dosingDelaySec_; }
ReservoirConfig::DosingMode ReservoirConfig::dosingMode() { return dosingMode_; }
float ReservoirConfig::autoEcIntervalSec() { return autoEcIv_; }
bool ReservoirConfig::autoEcEnabled() { return autoEc_; }
float ReservoirConfig::autoPhIntervalSec() { return autoPhIv_; }
bool ReservoirConfig::autoPhEnabled() { return autoPh_; }
float ReservoirConfig::maxStepEc() { return maxStepEc_; }
float ReservoirConfig::maxStepPh() { return maxStepPh_; }
float ReservoirConfig::dosingConstEc() { return dosingConstEc_; }
float ReservoirConfig::dosingConstPh() { return dosingConstPh_; }
bool ReservoirConfig::dosingArmed() { return dosingArmed_; }
bool ReservoirConfig::autoEcLive() { return dosingArmed_ && autoEc_; }
bool ReservoirConfig::autoPhLive() { return dosingArmed_ && autoPh_; }
bool ReservoirConfig::autoUiLocked() { return autoUiLocked_; }
bool ReservoirConfig::consumoDiarioEnabled() { return consumoDiario_; }
bool ReservoirConfig::consumoPh24hEnabled() { return consumoPh24h_; }

void ReservoirConfig::setVolumeL(float v) {
    volumeL_ = clampf(v, 1.0f, 10000.0f);
    persistAndSync();
}
void ReservoirConfig::setHomoSec(float v) {
    homoSec_ = clampf(v, 0.0f, 3600.0f);
    persistAndSync();
}
void ReservoirConfig::setNutrientGapSec(float v) {
    nutGapSec_ = clampf(v, 0.0f, 600.0f);
    persistAndSync();
}
void ReservoirConfig::setPulseMl(float v) {
    pulseMl_ = clampf(v, 0.1f, 50.0f);
    pulseMl_ = static_cast<float>(static_cast<int>(pulseMl_ * 10.0f + 0.5f)) / 10.0f;
    persistAndSync();
}
void ReservoirConfig::setPulseGapSec(float v) {
    pulseGapSec_ = clampf(v, 0.0f, 120.0f);
    persistAndSync();
}
void ReservoirConfig::setDosingDelaySec(float v) {
    dosingDelaySec_ = clampf(v, 0.0f, 600.0f);
    persistAndSync();
}
void ReservoirConfig::setDosingMode(DosingMode m) {
    dosingMode_ = m;
    persistAndSync();
}
void ReservoirConfig::setAutoEcIntervalSec(float v) {
    autoEcIv_ = clampf(v, 5.0f, 3600.0f);
    persistAndSync();
}
void ReservoirConfig::setAutoEcEnabled(bool on) {
    autoEc_ = on;
    pushAutoFlags_ = true;
    persistAndSync();
}
void ReservoirConfig::setAutoPhIntervalSec(float v) {
    autoPhIv_ = clampf(v, 5.0f, 3600.0f);
    persistAndSync();
}
void ReservoirConfig::setAutoPhEnabled(bool on) {
    autoPh_ = on;
    pushAutoFlags_ = true;
    persistAndSync();
}

void ReservoirConfig::adoptAutoFromMaster(bool ecOn, bool phOn) {
    if (autoEc_ == ecOn && autoPh_ == phOn) {
        return;
    }
    autoEc_ = ecOn;
    autoPh_ = phOn;
    Serial.printf("[HMI AUTO] master autoEc=%d autoPh=%d\n", ecOn ? 1 : 0, phOn ? 1 : 0);
    if (batchEdit_) {
        return;
    }
    save();
}

void ReservoirConfig::adoptLoopFromMaster(const LoopMirror& in) {
    if (batchEdit_) {
        return;
    }
    bool changed = false;
    auto takeFloat = [&](float& dst, bool has, float value, float lo, float hi, float eps) {
        if (!has) {
            return;
        }
        const float next = clampf(value, lo, hi);
        if (fabsf(dst - next) <= eps) {
            return;
        }
        dst = next;
        changed = true;
    };
    auto takeBool = [&](bool& dst, bool has, bool value) {
        if (!has || dst == value) {
            return;
        }
        dst = value;
        changed = true;
    };
    takeFloat(maxStepEc_, in.hasMaxStepEc, in.maxStepEcPct, 5.0f, 100.0f, 0.4f);
    takeFloat(maxStepPh_, in.hasMaxStepPh, in.maxStepPhPct, 5.0f, 100.0f, 0.4f);
    takeFloat(autoEcIv_, in.hasEcIv, in.ecIv, 5.0f, 3600.0f, 0.5f);
    takeFloat(autoPhIv_, in.hasPhIv, in.phIv, 5.0f, 3600.0f, 0.5f);
    takeFloat(volumeL_, in.hasVolume, in.volumeL, 1.0f, 10000.0f, 0.05f);
    takeFloat(homoSec_, in.hasHomo, in.homoSec, 0.0f, 3600.0f, 0.5f);
    takeFloat(pulseMl_, in.hasPulseMl, in.pulseMl, 0.1f, 50.0f, 0.05f);
    takeFloat(pulseGapSec_, in.hasPulseGap, in.pulseGapSec, 0.0f, 120.0f, 0.05f);
    takeBool(consumoDiario_, in.hasConsumoEc, in.consumoEc);
    takeBool(consumoPh24h_, in.hasConsumoPh, in.consumoPh);
    takeBool(autoEc_, in.hasAutoEc, in.autoEc);
    takeBool(autoPh_, in.hasAutoPh, in.autoPh);
    if (in.hasDilution && dilAuto_ != in.dilAuto) {
        dilAuto_ = in.dilAuto;
        changed = true;
    }
    if (in.hasDilDrainMac && strncmp(dilDrainMac_, in.dilDrainMac, 18) != 0) {
        copyMac(dilDrainMac_, in.dilDrainMac);
        changed = true;
    }
    if (in.hasDilDrainR && dilDrainR_ != in.dilDrainR) {
        dilDrainR_ = in.dilDrainR;
        changed = true;
    }
    if (in.hasDilFillMac && strncmp(dilFillMac_, in.dilFillMac, 18) != 0) {
        copyMac(dilFillMac_, in.dilFillMac);
        changed = true;
    }
    if (in.hasDilFillR && dilFillR_ != in.dilFillR) {
        dilFillR_ = in.dilFillR;
        changed = true;
    }
    auto takeExtras = [&](bool has, const int *src, int *dst) {
        if (!has) {
            return;
        }
        bool differ = false;
        for (int i = 0; i < 3; ++i) {
            if (dst[i] != src[i]) {
                differ = true;
                break;
            }
        }
        if (!differ) {
            return;
        }
        for (int i = 0; i < 3; ++i) {
            dst[i] = src[i];
        }
        changed = true;
    };
    takeExtras(in.hasDilDrainX, in.dilDrainX, dilDrainX_);
    takeExtras(in.hasDilFillX, in.dilFillX, dilFillX_);
    if (!changed) {
        return;
    }
    pushAutoFlags_ = false;
    save();
    Serial.printf("[HMI LOOP] web Aec=%.0f Aph=%.0f cons=%d/%d auto=%d/%d dil=%d d=%d f=%d\n",
                  maxStepEc_, maxStepPh_, consumoDiario_ ? 1 : 0, consumoPh24h_ ? 1 : 0,
                  autoEc_ ? 1 : 0, autoPh_ ? 1 : 0, dilAuto_ ? 1 : 0, dilDrainR_, dilFillR_);
}

bool ReservoirConfig::takeAutoPush() {
    const bool push = pushAutoFlags_;
    pushAutoFlags_ = false;
    return push;
}

bool ReservoirConfig::dilutionAuto() { return dilAuto_; }
const char *ReservoirConfig::dilutionDrainMac() { return dilDrainMac_; }
int ReservoirConfig::dilutionDrainRelay() { return dilDrainR_; }
const char *ReservoirConfig::dilutionFillMac() { return dilFillMac_; }
int ReservoirConfig::dilutionFillRelay() { return dilFillR_; }

int ReservoirConfig::dilutionDrainExtra(int index) {
    if (index < 0 || index > 2) {
        return -1;
    }
    return dilDrainX_[index];
}

int ReservoirConfig::dilutionFillExtra(int index) {
    if (index < 0 || index > 2) {
        return -1;
    }
    return dilFillX_[index];
}

int ReservoirConfig::dilutionExtraCount(bool drain) {
    const int *src = drain ? dilDrainX_ : dilFillX_;
    int n = 0;
    for (int i = 0; i < 3; ++i) {
        if (src[i] >= 0 && src[i] <= 7) {
            n++;
        }
    }
    return n;
}

void ReservoirConfig::setDilutionExtras(const int drainExtra[3], const int fillExtra[3]) {
    for (int i = 0; i < 3; ++i) {
        const int d = drainExtra ? drainExtra[i] : -1;
        const int f = fillExtra ? fillExtra[i] : -1;
        dilDrainX_[i] = (d >= 0 && d <= 7) ? d : -1;
        dilFillX_[i] = (f >= 0 && f <= 7) ? f : -1;
    }
}

void ReservoirConfig::setDilution(bool on, const char *drainMac, int drainRelay, const char *fillMac,
                                  int fillRelay) {
    dilAuto_ = on;
    copyMac(dilDrainMac_, drainMac);
    dilDrainR_ = drainRelay;
    copyMac(dilFillMac_, fillMac);
    dilFillR_ = fillRelay;
    pushDilution_ = true;
    syncToMaster();
}

bool ReservoirConfig::takeDilutionPush() {
    const bool push = pushDilution_;
    pushDilution_ = false;
    return push;
}
void ReservoirConfig::setMaxStepEc(float pct) {
    maxStepEc_ = normalizeAggrPct(pct);
    persistAndSync();
}
void ReservoirConfig::setMaxStepPh(float pct) {
    maxStepPh_ = normalizeAggrPct(pct);
    persistAndSync();
}
void ReservoirConfig::setDosingConstEc(float v) {
    dosingConstEc_ = clampf(v, 0.0f, 10.0f);
    persistAndSync();
}
void ReservoirConfig::setDosingConstPh(float v) {
    dosingConstPh_ = clampf(v, 0.0f, 100.0f);
    persistAndSync();
}
void ReservoirConfig::setDosingArmed(bool on) {
    dosingArmed_ = on;
    /* Reenviar prefs con el candado para que Master publique ON efectivo a la web. */
    pushAutoFlags_ = true;
    persistAndSync();
}
void ReservoirConfig::setAutoUiLocked(bool on) {
    autoUiLocked_ = on;
    if (batchEdit_) {
        return;
    }
    save();
}

void ReservoirConfig::setConsumoDiarioEnabled(bool on) {
    consumoDiario_ = on;
    persistAndSync();
}

void ReservoirConfig::setConsumoPh24hEnabled(bool on) {
    consumoPh24h_ = on;
    persistAndSync();
}

bool ReservoirConfig::manualDoseAllowed() { return !dosingArmed_; }
