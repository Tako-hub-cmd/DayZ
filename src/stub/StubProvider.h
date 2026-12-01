#pragma once
#include "data/IDataProvider.h"

namespace stub {

// Feste Werte, keine Datenquelle, kein Netzwerk. Dient nur dazu, jede Ansicht sichtbar und bedienbar zu machen.
class StubProvider final : public data::IDataProvider {
public:
    data::Status status() const override;
    data::Profile profile() const override;
    std::span<const data::Stat> stats() const override;
    std::span<const data::HistoryEntry> history() const override;
    data::PreviewEntity previewEntity() const override;
    std::span<const data::Blip> blips() const override;
    float headingDeg() const override;
    std::span<const data::MapInfo> maps() const override;
    std::span<const data::LootCategory> lootCategories() const override;
    std::span<const data::LootItem> lootItems() const override;
    std::span<const data::Alert> alerts() const override;
    data::LoginResult login(std::string_view user, std::string_view password) override;
    data::LoginResult loginWithPlatform() override;
};

}  // namespace stub
