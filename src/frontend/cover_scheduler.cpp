#include "poster_wall.h"

std::string PosterWall::CoverBase(SystemKey sys, const std::string& short_name) const
{
    return asset_dir_ + "assets\\covers\\" + PlatformForSys(sys).sys_dir + "\\" + short_name;
}

void PosterWall::QueuePageCoverPrefetch(int target, std::vector<CoverRequest>& requests)
{
    if (!roms_ || target < 0 || target >= page_count_) return;
    const size_t start = (size_t)target * 8;
    for (size_t i = start; i < start + 8 && i < roms_->size(); ++i)
    {
        const RomEntry& entry = (*roms_)[i];
        const SystemKey sys = i < rom_systems_.size() ? rom_systems_[i] : Platform().sys;
        if (entry.short_name.empty() || entry.ext == "/" ||
            (entry.ext == ".zip" && RomScanner::IsCollection(sys, entry.short_name + entry.ext)))
            continue;
        const std::string key = std::string(PlatformForSys(sys).sys_dir) + "_" + entry.short_name;
        const std::string base = CoverBase(sys, entry.short_name);
        requests.push_back(CoverRequest(key, base + ".dds", base + ".png"));
    }
}

void PosterWall::SchedulePageCovers()
{
    Invalidate();
    const DWORD now = GetTickCount();
    const int direction = category_ == last_cover_category_ && page_ < last_cover_page_ ? -1 : 1;
    rapid_pages_ = last_cover_category_ >= 0 && now - last_page_tick_ < 180;
    last_cover_category_ = category_;
    last_cover_page_ = page_;
    last_page_tick_ = now;

    std::set<std::string> pinned;
    for (size_t i = 0; i < cards_.size(); ++i)
    {
        DisplayCard& card = cards_[i];
        if (card.short_name.empty()) continue;
        pinned.insert(card.cover_key);
        if (!cover_cache_.IsAsyncEnabled()) continue;
        card.cover_checked = true;
        card.cover_pending = !cover_cache_.TryGetCachedInfo(card.cover_key, &card.cover);
    }
    cover_cache_.SetPinnedKeys(pinned);
    if (!cover_cache_.IsAsyncEnabled()) return;

    prefetch_direction_ = direction;
    SubmitCoverWindow();
}

void PosterWall::SubmitCoverWindow()
{
    std::vector<CoverRequest> requests;
    requests.reserve(rapid_pages_ ? 8 : 24);
    for (size_t i = 0; i < cards_.size(); ++i)
    {
        const DisplayCard& card = cards_[i];
        if (!card.cover_pending) continue;
        const std::string base = CoverBase(card.sys, card.short_name);
        requests.push_back(CoverRequest(card.cover_key, base + ".dds", base + ".png"));
    }
    // Avoid constructing adjacent paths for transient pages during fast scrolling.
    if (!rapid_pages_)
    {
        QueuePageCoverPrefetch(page_ + prefetch_direction_, requests);
        QueuePageCoverPrefetch(page_ - prefetch_direction_, requests);
    }
    cover_cache_.Schedule(requests, rapid_pages_);
}

void PosterWall::UpdateCovers()
{
    if (!cover_cache_.IsAsyncEnabled()) return;
    if (rapid_pages_ && GetTickCount() - last_page_tick_ >= 140)
    {
        rapid_pages_ = false;
        SubmitCoverWindow();
    }
#ifdef _XBOX
    const int limit = rapid_pages_ ? 1 : 2;
    const double budget = 1.5;
#else
    const int limit = rapid_pages_ ? 1 : 3;
    const double budget = 2.0;
#endif
    if (!cover_cache_.PumpAsync(limit, budget)) return;
    for (size_t i = 0; i < cards_.size(); ++i)
    {
        DisplayCard& card = cards_[i];
        if (card.cover_pending && cover_cache_.TryGetCachedInfo(card.cover_key, &card.cover))
        {
            card.cover_pending = false;
            if (card.cover.texture) Invalidate();
        }
    }
}
