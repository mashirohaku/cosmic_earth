#pragma once
#include <mooncake.h>
#include <apps/common/key_manager/key_manager.h>
#include <memory>
#include <string>
#include <M5GFX.h>
#include "history.h"

class AppCosmicEarth : public mooncake::AppAbility {
public:
    AppCosmicEarth();
    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;
private:
    void draw();
    void receive();
    bool prepareEarth();
    void updateEarth(uint32_t now);
    void selectHistory(std::size_t index);
    void loadHistory();
    void saveHistory();
    std::unique_ptr<input::KeyManager> keys_;
    std::unique_ptr<M5Canvas> earth_;
    std::unique_ptr<M5Canvas> map_;
    std::unique_ptr<uint32_t[]> earth_lookup_;
    int socket_ = -1;
    uint32_t last_frame_ = 0, meteor_start_ = 0;
    uint32_t last_globe_ = 0, overlay_start_ = 0;
    bool has_event_ = false;
    bool has_position_ = false, retracted_ = false, has_meteor_ = false, neutrino_ = false;
    bool credits_ = false;
    std::string id_, grade_, kind_, last_packet_;
    float ra_ = 0, dec_ = 0, probability_ = -1;
    int rarity_ = -1;
    CosmicHistory history_;
    std::size_t history_index_ = 0;
};
