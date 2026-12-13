#include "app_cosmic_earth.h"
#include <icon_imu.h>
#include <hal/hal.h>
#include <ArduinoJson.h>
#include <lwip/sockets.h>
#include <fcntl.h>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <new>
#include <nvs.h>
#include <esp_log.h>

namespace { constexpr int GlobeSize = 340; constexpr uint32_t OverlayMs = 15000; }

namespace {
const char* japaneseKind(const std::string& kind) {
    if (kind == "ICECUBE NEUTRINO") return "ニュートリノ候補";
    if (kind == "ICECUBE GW FOLLOWUP") return "重力波のニュートリノ探索";
    if (kind == "CHIME RADIO BURST") return "CHIME：高速電波バースト";
    if (kind == "DSA-110 RADIO BURST") return "DSA：高速電波バースト";
    if (kind == "EINSTEIN X-RAY") return "突発Ｘ線の候補";
    if (kind == "SWIFT GAMMA") return "ガンマ線バースト候補";
    if (kind == "LVK GRAVITY WAVE") return "重力波の候補";
    if (kind == "MAXI KNOWN X-RAY") return "既知のＸ線天体";
    if (kind == "MAXI NEW X-RAY") return "未知のＸ線天体候補";
    if (kind == "SUPER-K NEUTRINO") return "超新星ニュートリノ候補";
    if (kind == "SNEWS2 NEUTRINO") return "超新星ニュートリノ候補";
    if (kind == "PAST ICECUBE") return "過去：ニュートリノ候補";
    if (kind == "PAST SUPERNOVA") return "過去：超新星爆発";
    if (kind == "DEMO ALERT") return "テスト表示";
    return "宇宙の速報";
}
}

extern const uint8_t earth_image_start[] asm("_binary_earth_eox_2025_jpg_start");
extern const uint8_t earth_image_end[] asm("_binary_earth_eox_2025_jpg_end");

bool AppCosmicEarth::prepareEarth() {
    auto& display = GetHAL().getDisplay();
    auto map = std::make_unique<M5Canvas>(&display);
    map->setColorDepth(16);
    if (!map->createSprite(1024, 512)) return false;
    if (!map->drawJpg(earth_image_start, earth_image_end - earth_image_start)) return false;
    auto globe = std::make_unique<M5Canvas>(&display);
    globe->setColorDepth(16);
    if (!globe->createSprite(GlobeSize, GlobeSize)) return false;
    auto lookup = std::unique_ptr<uint32_t[]>(new (std::nothrow) uint32_t[GlobeSize * GlobeSize]);
    if (!lookup) return false;
    constexpr float pi = 3.14159265358979323846f;
    constexpr float lat0 = 20.0f * pi / 180.0f;
    constexpr float lon0 = 110.0f * pi / 180.0f;
    for (int y = 0; y < GlobeSize; ++y) {
        for (int x = 0; x < GlobeSize; ++x) {
            const float sx = (x - (GlobeSize-1)*0.5f) / ((GlobeSize-1)*0.5f);
            const float sy = ((GlobeSize-1)*0.5f - y) / ((GlobeSize-1)*0.5f);
            const float r2 = sx * sx + sy * sy;
            if (r2 > 1.0f) { lookup[y * GlobeSize + x] = UINT32_MAX; continue; }
            const float z = std::sqrt(1.0f - r2);
            const float lat = std::asin(std::clamp(sy * std::cos(lat0) + z * std::sin(lat0), -1.0f, 1.0f));
            float lon = lon0 + std::atan2(sx, z * std::cos(lat0) - sy * std::sin(lat0));
            if (lon > pi) lon -= 2 * pi;
            if (lon < -pi) lon += 2 * pi;
            const int mx = std::clamp(int((lon / (2 * pi) + .5f) * 1024), 0, 1023);
            const int my = std::clamp(int((.5f - lat / pi) * 512), 0, 511);
            lookup[y * GlobeSize + x] = (uint32_t(my) << 10) | uint32_t(mx);
        }
        if ((y & 31) == 0) GetHAL().feedTheDog();
    }
    earth_lookup_ = std::move(lookup);
    map_ = std::move(map);
    earth_ = std::move(globe);
    updateEarth(GetHAL().millis());
    return true;
}

void AppCosmicEarth::updateEarth(uint32_t now) {
    if (!map_ || !earth_ || !earth_lookup_) return;
    const int shift = int((uint64_t(now) * 1024 / 90000) % 1024);
    earth_->fillSprite(0x0004);
    for (int y = 0; y < GlobeSize; ++y) {
        for (int x = 0; x < GlobeSize; ++x) {
            const uint32_t p = earth_lookup_[y * GlobeSize + x];
            if (p != UINT32_MAX) earth_->drawPixel(x, y, map_->readPixel((int(p & 1023) - shift + 1024) & 1023, p >> 10));
        }
        if ((y & 31) == 0) GetHAL().feedTheDog();
    }
    last_globe_ = now;
}

AppCosmicEarth::AppCosmicEarth() {
    setAppInfo().name = "Cosmic Earth";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_imu);
}
void AppCosmicEarth::selectHistory(std::size_t index) {
    if (index >= history_.size()) return;
    const auto& e = history_.at(index);
    history_index_ = index;
    id_ = e.id; kind_ = e.kind; grade_ = e.grade;
    ra_ = e.ra; dec_ = e.dec; probability_ = e.probability;
    rarity_ = e.rarity; has_position_ = e.has_position; retracted_ = e.retracted;
    neutrino_ = kind_.find("NEUTRINO") != std::string::npos || kind_ == "ICECUBE GW FOLLOWUP" || kind_ == "PAST ICECUBE";
    has_event_ = true;
}

void AppCosmicEarth::loadHistory() {
    nvs_handle_t h;
    if (nvs_open("cosmic_history", NVS_READONLY, &h) != ESP_OK) return;
    size_t size = 0;
    auto err = nvs_get_str(h, "events", nullptr, &size);
    if (err != ESP_OK || size == 0 || size > 8192) { nvs_close(h); return; }
    std::string data(size, '\0');
    err = nvs_get_str(h, "events", data.data(), &size);
    nvs_close(h);
    if (err != ESP_OK) return;
    JsonDocument doc;
    if (deserializeJson(doc, data.c_str())) return;
    JsonArray items = doc["items"].as<JsonArray>();
    if (items.isNull() || items.size() > CosmicHistory::capacity) return;
    history_.clear();
    for (int i = int(items.size()) - 1; i >= 0; --i) {
        JsonObject o = items[i];
        CosmicEvent e;
        e.id = o["id"] | ""; e.kind = o["kind"] | ""; e.grade = o["grade"] | "UNKNOWN";
        if (e.id.empty() || e.kind.empty() || e.id.size() > 40 || e.kind.size() > 40) continue;
        e.ra = o["ra"] | 0.0f; e.dec = o["dec"] | 0.0f; e.probability = o["probability"] | -1.0f;
        e.rarity = o["rarity"] | -1; e.has_position = o["has_position"] | false; e.retracted = o["retracted"] | false;
        history_.upsert(std::move(e));
    }
    if (history_.size()) selectHistory(0);
}

void AppCosmicEarth::saveHistory() {
    JsonDocument doc;
    JsonArray items = doc["items"].to<JsonArray>();
    for (std::size_t i = 0; i < history_.size(); ++i) {
        const auto& e = history_.at(i);
        JsonObject o = items.add<JsonObject>();
        o["id"] = e.id; o["kind"] = e.kind; o["grade"] = e.grade;
        o["ra"] = e.ra; o["dec"] = e.dec; o["probability"] = e.probability;
        o["rarity"] = e.rarity; o["has_position"] = e.has_position; o["retracted"] = e.retracted;
    }
    std::string data;
    serializeJson(doc, data);
    nvs_handle_t h;
    auto err = nvs_open("cosmic_history", NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_str(h, "events", data.c_str());
        if (err == ESP_OK) err = nvs_commit(h);
        nvs_close(h);
    }
    if (err != ESP_OK) ESP_LOGW("CosmicEarth", "history save failed: %s", esp_err_to_name(err));
}

void AppCosmicEarth::onCreate() { loadHistory(); overlay_start_ = GetHAL().millis() - OverlayMs; }
void AppCosmicEarth::onOpen() {
    keys_ = std::make_unique<input::KeyManager>();
    credits_ = false;
    prepareEarth();
    last_frame_ = 0;
}
void AppCosmicEarth::receive() {
    if (!GetHAL().getWifiStatus().connected) {
        if (socket_ >= 0) { closesocket(socket_); socket_ = -1; }
        return;
    }
    if (socket_ < 0) {
    socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_ >= 0) {
        int flags = fcntl(socket_, F_GETFL, 0);
        fcntl(socket_, F_SETFL, flags | O_NONBLOCK);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(45454);
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        if (bind(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
            closesocket(socket_); socket_ = -1;
        }
    }
    }
    if (socket_ < 0) return;
    char buffer[512];
    int n = recv(socket_, buffer, sizeof(buffer) - 1, 0);
    if (n <= 0 || n >= int(sizeof(buffer) - 1)) return;
    buffer[n] = '\0';
    JsonDocument doc;
    if (deserializeJson(doc, buffer)) return;
    const char* id = doc["id"] | "";
    const char* grade = doc["grade"] | "UNKNOWN";
    const char* kind = doc["kind"] | "ICECUBE NEUTRINO";
    bool retracted = doc["retracted"] | false;
    if (!*id || std::char_traits<char>::length(id) > 40 || std::char_traits<char>::length(kind) > 40) return;
    const bool has_position = doc["ra"].is<float>() && doc["dec"].is<float>();
    float ra = has_position ? doc["ra"].as<float>() : 0;
    float dec = has_position ? doc["dec"].as<float>() : 0;
    if (has_position && (!std::isfinite(ra) || !std::isfinite(dec) || ra < 0 || ra >= 360 || dec < -90 || dec > 90)) return;
    const bool is_new_event = history_.find(kind, id) == history_.size();
    if (retracted && is_new_event) return;
    std::string key(buffer, n);
    if (key == last_packet_) return;
    last_packet_ = key;
    CosmicEvent incoming;
    incoming.id = id; incoming.grade = grade; incoming.kind = kind; incoming.ra = ra; incoming.dec = dec;
    incoming.has_position = has_position; incoming.retracted = retracted;
    incoming.probability = doc["p_astro"] | -1.0f;
    incoming.rarity = doc["rarity"] | -1;
    if (incoming.rarity < 1 || incoming.rarity > 5) incoming.rarity = -1;
    selectHistory(history_.upsert(std::move(incoming)));
    saveHistory();
    overlay_start_ = GetHAL().millis();
    const bool first_notice = doc["new"] | is_new_event;
    if (retracted || is_new_event) has_meteor_ = false;
    if (first_notice && !retracted && rarity_ > 0) { meteor_start_ = GetHAL().millis(); has_meteor_ = true; }
}
void AppCosmicEarth::onRunning() {
    const auto event = keys_->update();
    if (event == input::KeyEvent::GoHome) { close(); return; }
    if (event == input::KeyEvent::GoNext) credits_ = !credits_;
    if (event == input::KeyEvent::GoPrevious && history_.size()) {
        const auto now = GetHAL().millis();
        if (uint32_t(now - overlay_start_) >= OverlayMs) selectHistory(0);
        else selectHistory((history_index_ + 1) % history_.size());
        has_meteor_ = false;
        overlay_start_ = now;
    }
    receive();
    auto now = GetHAL().millis();
    if (!credits_ && now - last_globe_ >= 500) updateEarth(now);
    if (now - last_frame_ >= 80) { last_frame_ = now; draw(); }
    GetHAL().delay(5);
}
void AppCosmicEarth::draw() {
    auto& hal = GetHAL(); auto& d = hal.getDisplay();
    hal.beginDisplayFrame();
    d.setFont(&fonts::lgfxJapanGothic_24);
    d.setTextSize(1);
    d.fillScreen(TFT_BLACK);
    if (credits_) {
        d.setTextDatum(middle_center); d.setTextColor(TFT_WHITE);
        d.drawString("画像の出典",233,110);
        d.drawString("EOxCloudless",233,150);
        d.drawString("cloudless.eox.at",233,177);
        d.drawString("by EOX IT Services GmbH",233,204);
        d.drawString("Contains modified",233,231);
        d.drawString("Copernicus Sentinel",233,258);
        d.drawString("data 2025",233,285);
        d.drawString("CC BY-NC-SA 4.0",233,312);
        d.drawString("B：戻る　A+B：ホーム",233,350);
        hal.presentDisplayFrame(); return;
    }
    for (int i = 0; i < 58; ++i) {
        int x = 30 + (i * 131 + 37) % 406, y = 36 + (i * 83 + 19) % 385;
        if ((x-233)*(x-233)+(y-233)*(y-233) < 218*218) d.fillCircle(x,y,(i%11==0)?2:1,0x6b6f);
    }
    d.fillCircle(233,220,176,0x0148);
    if (earth_) earth_->pushSprite(63,50,0x0004);
    else { d.fillCircle(233,220,170,0x0352); }
    d.drawCircle(233,220,170,0x4dff);
    const uint32_t age = hal.millis() - meteor_start_;
    auto drawMeteors = [&]() {
    if (has_meteor_ && age < 15000 && rarity_ > 0) {
        constexpr int counts[] = {0, 3, 6, 10, 16, 24};
        int count = counts[rarity_];
        for (int j=0; j<count; ++j) {
            const int elapsed = int(age) - j * 15000 / count;
            if (elapsed < 0 || elapsed >= 900) continue;
            const float t = float(elapsed) / 900.0f;
            const int x0 = 125 + (j * 83) % 210;
            const int x = neutrino_ ? x0 + int(24*t) : x0 + int(100*t);
            const int y = neutrino_ ? 378 - int(310*t) : 66 + int(285*t);
            uint16_t color = TFT_WHITE;
            if (rarity_ == 2) color = d.color565(150,200,255);
            if (rarity_ == 3) color = d.color565(140,255,170);
            if (rarity_ == 4) color = d.color565(255,210,90);
            if (rarity_ == 5) {
                float hue = float(age % 3000) * 6.2831853f / 3000.0f;
                color = d.color565(uint8_t(128+127*std::sin(hue)), uint8_t(128+127*std::sin(hue+2.094f)), uint8_t(128+127*std::sin(hue+4.189f)));
            }
            const int tailx = neutrino_ ? x-5 : x-26;
            const int taily = neutrino_ ? y+55 : y-55;
            d.drawLine(tailx,taily,x,y,color);
            d.drawLine(tailx+1,taily,x+1,y,color);
            d.fillCircle(x,y,3,color);
        }
    }
    };
    d.setTextDatum(middle_center); d.setTextColor(TFT_WHITE);
    if (has_event_ && uint32_t(hal.millis() - overlay_start_) < OverlayMs) {
        const auto text = [&](const char* value, int x, int y, uint16_t color) {
            d.setTextColor(TFT_BLACK);
            d.drawString(value, x-1, y); d.drawString(value, x+1, y);
            d.drawString(value, x, y-1); d.drawString(value, x, y+1);
            d.setTextColor(color); d.drawString(value, x, y);
        };
        text(japaneseKind(kind_),233,160,retracted_ ? TFT_RED : 0x7dff);
        char line[96];
        if (retracted_) snprintf(line,sizeof(line),"この速報は取り消し");
        else if (has_position_) snprintf(line,sizeof(line),"赤経 %.2f  赤緯 %+.2f 度",ra_,dec_);
        else snprintf(line,sizeof(line),"観測方向は未発表");
        text(line,233,193,TFT_WHITE);
        if (grade_ == "GOLD" || grade_ == "BRONZE") {
            const char* grade = grade_ == "GOLD" ? "ゴールド" : "ブロンズ";
            if (probability_ >= 0 && probability_ <= 1) snprintf(line,sizeof(line),"%s　宇宙起源 %.0f%%", grade, probability_*100);
            else snprintf(line,sizeof(line),"%s", grade);
            text(line,233,222,TFT_WHITE);
        }
        text("レア度",89,263,0x9cf3);
        constexpr float pi = 3.14159265358979323846f;
        for (int star=0; star<5; ++star) {
            const int cx = 145 + star*42, cy = 264;
            uint16_t color = rarity_ > star ? 0xffe0 : 0x630c;
            int px[10], py[10];
            for (int k=0; k<10; ++k) {
                float a = -pi/2 + k*pi/5, radius = k%2 ? 7.0f : 15.0f;
                px[k] = cx + int(std::cos(a)*radius); py[k] = cy + int(std::sin(a)*radius);
            }
            for (int k=0; k<10; ++k) d.fillTriangle(cx,cy,px[k],py[k],px[(k+1)%10],py[(k+1)%10],color);
        }
        if (rarity_ < 0) text("レア度未設定",233,292,TFT_WHITE);
        std::string visible_id = id_.size() > 19 ? id_.substr(0, 16) + "..." : id_;
        char history_line[96];
        snprintf(history_line, sizeof(history_line), "%s  %u/%u", visible_id.c_str(),
                 unsigned(history_index_ + 1), unsigned(history_.size()));
        text(history_line,233,310,TFT_WHITE);
    }
    drawMeteors();
    hal.presentDisplayFrame();
}
void AppCosmicEarth::onClose() {
    if (socket_ >= 0) { closesocket(socket_); socket_ = -1; }
    earth_.reset(); map_.reset(); earth_lookup_.reset(); keys_.reset();
    GetHAL().getDisplay().setFont(nullptr);
    GetHAL().invalidateMooncakeFrame();
}
