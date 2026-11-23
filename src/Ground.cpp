#include "Ground.h"
#include "Settings.h"

namespace HW::Ground
{
    namespace
    {
        constexpr std::uint16_t kMarker = 0x4857;  // "HW" in the unused 16th halfword
        constexpr float         kSink = 30000.0f;
        constexpr std::int32_t  kCellsPerOrigin = 12;
        constexpr float         kCellSize = 4096.0f;

        std::string g_verdict{ "not run yet" };

        float HalfToFloat(std::uint16_t h)
        {
            const std::uint32_t sign = (h & 0x8000u) << 16;
            std::uint32_t       exp = (h >> 10) & 0x1F;
            std::uint32_t       man = h & 0x3FF;
            std::uint32_t       bits;
            if (exp == 0) {
                if (man == 0) {
                    bits = sign;
                } else {
                    exp = 127 - 15 + 1;
                    while ((man & 0x400) == 0) {
                        man <<= 1;
                        --exp;
                    }
                    man &= 0x3FF;
                    bits = sign | (exp << 23) | (man << 13);
                }
            } else if (exp == 31) {
                bits = sign | 0x7F800000u | (man << 13);
            } else {
                bits = sign | ((exp + 127 - 15) << 23) | (man << 13);
            }
            float f;
            std::memcpy(&f, &bits, 4);
            return f;
        }

        std::uint16_t FloatToHalf(float f)
        {
            std::uint32_t x;
            std::memcpy(&x, &f, 4);
            const std::uint32_t sign = (x >> 16) & 0x8000u;
            std::int32_t        exp = static_cast<std::int32_t>((x >> 23) & 0xFF) - 127 + 15;
            std::uint32_t       man = x & 0x7FFFFF;
            if (exp <= 0) {
                return static_cast<std::uint16_t>(sign);
            }
            if (exp >= 31) {
                return static_cast<std::uint16_t>(sign | 0x7BFF);  // clamp to max finite
            }
            std::uint32_t h = sign | (static_cast<std::uint32_t>(exp) << 10) | (man >> 13);
            if (man & 0x1000) {
                ++h;  // round half up
            }
            return static_cast<std::uint16_t>(h);
        }

        bool Upload(RE::BSGraphics::VertexBuffer* a_vb, CullStats& a_stats)
        {
            if (!a_vb->buffer) {
                ++a_stats.uploadFailed;
                return false;
            }
            // 0.0.1 took the context from Renderer runtime data; on 1.7.104 that offset is the device
            // ("forwarder"), so the upload never reached the GPU. Ask the buffer for its own device instead.
            REX::W32::ID3D11Device*        device = nullptr;
            REX::W32::ID3D11DeviceContext* context = nullptr;
            a_vb->buffer->GetDevice(&device);
            if (device) {
                device->GetImmediateContext(&context);
            }
            if (!context) {
                if (device) {
                    device->Release();
                }
                ++a_stats.uploadFailed;
                return false;
            }
            bool                         ok = false;
            REX::W32::D3D11_BUFFER_DESC desc{};
            a_vb->buffer->GetDesc(&desc);
            if (desc.usage == REX::W32::D3D11_USAGE_DEFAULT) {
                context->UpdateSubresource(a_vb->buffer, 0, nullptr, a_vb->m_data, 0, 0);
                ok = true;
            } else if (desc.usage == REX::W32::D3D11_USAGE_DYNAMIC) {
                REX::W32::D3D11_MAPPED_SUBRESOURCE mapped{};
                if (context->Map(a_vb->buffer, 0, REX::W32::D3D11_MAP_WRITE_DISCARD, 0, &mapped) >= 0 && mapped.data) {
                    std::memcpy(mapped.data, a_vb->m_data, std::min<std::size_t>(a_vb->byteWidth, desc.byteWidth));
                    context->Unmap(a_vb->buffer, 0);
                    ok = true;
                } else {
                    ++a_stats.uploadFailed;
                }
            } else {
                ++a_stats.immutable;
            }
            if (ok) {
                ++a_stats.uploads;
                a_stats.lastUsage = static_cast<std::uint32_t>(desc.usage);
            }
            context->Release();
            device->Release();
            return ok;
        }

        // Disable/enable exactly like the console command, which reliably drops the 3D of
        // trees and plants. Falls back to the raw vfunc if the script form can't be created.
        void ConsoleOnRef(RE::TESObjectREFR* a_ref, const char* a_cmd)
        {
            static RE::Script* script = [] {
                auto* factory = RE::IFormFactory::GetConcreteFormFactoryByType<RE::Script>();
                return factory ? factory->Create() : nullptr;
            }();
            if (script) {
                script->SetCommand(a_cmd);
                script->CompileAndRun(a_ref);
            } else if (std::strcmp(a_cmd, "disable") == 0) {
                a_ref->Disable();
            } else {
                a_ref->Enable(false);
            }
        }

        void CollectCells(const RE::NiPoint3& a_center, float a_radius, std::vector<RE::TESObjectCELL*>& a_out)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* ws = player ? player->GetWorldspace() : nullptr;
            if (!ws) {
                return;
            }
            const auto minX = static_cast<std::int32_t>(std::floor((a_center.x - a_radius) / kCellSize));
            const auto maxX = static_cast<std::int32_t>(std::floor((a_center.x + a_radius) / kCellSize));
            const auto minY = static_cast<std::int32_t>(std::floor((a_center.y - a_radius) / kCellSize));
            const auto maxY = static_cast<std::int32_t>(std::floor((a_center.y + a_radius) / kCellSize));
            auto* tes = RE::TES::GetSingleton();
            auto* grid = tes ? tes->gridCells : nullptr;
            if (!grid) {
                return;
            }
            const auto len = grid->length;
            for (std::uint32_t gx = 0; gx < len; ++gx) {
                for (std::uint32_t gy = 0; gy < len; ++gy) {
                    auto* cell = grid->GetCell(gx, gy);
                    if (!cell || !cell->IsExteriorCell() || !cell->IsAttached()) {
                        continue;
                    }
                    auto* c = cell->GetCoordinates();
                    if (c && c->cellX >= minX && c->cellX <= maxX && c->cellY >= minY && c->cellY <= maxY) {
                        a_out.push_back(cell);
                    }
                }
            }
        }
    }

    const char* GrassVerdict() { return g_verdict.c_str(); }

    std::vector<RE::FormID> ClearFlora(RE::TESObjectREFR* a_center, float a_radius)
    {
        std::vector<RE::FormID> out;
        auto* tes = RE::TES::GetSingleton();
        if (!tes || !a_center) {
            return out;
        }
        tes->ForEachReferenceInRange(a_center, a_radius, [&](RE::TESObjectREFR* ref) {
            if (!ref || ref == a_center || ref->IsDisabled() || ref->IsDeleted()) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            auto* base = ref->GetBaseObject();
            if (!base) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            const auto type = base->GetFormType();
            if (type == RE::FormType::Tree || type == RE::FormType::Flora) {
                if (ref->IsPersistent() || ref->GetFormID() >= 0xFF000000) {
                    return RE::BSContainer::ForEachResult::kContinue;  // quest-persistent or temporary: leave it alone
                }
                out.push_back(ref->GetFormID());
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
        for (const auto id : out) {  // disable after the walk, not during it
            if (auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id)) {
                ConsoleOnRef(ref, "disable");
            }
        }
        std::size_t still3D = 0;
        for (const auto id : out) {
            if (auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id); ref && ref->Get3D()) {
                ++still3D;
            }
        }
        logger::info("Flora: disabled {} TREE/FLOR references within {:.0f} units ({} still have 3D right after)", out.size(), a_radius, still3D);
        return out;
    }

    void RestoreFlora(const std::vector<RE::FormID>& a_refs)
    {
        std::size_t n = 0;
        for (const auto id : a_refs) {
            if (auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id); ref && ref->IsDisabled()) {
                ConsoleOnRef(ref, "enable");
                ++n;
            }
        }
        logger::info("Flora: re-enabled {} of {} references", n, a_refs.size());
    }

    CullStats CullGrass(const RE::NiPoint3& a_center, float a_radius, bool a_restore)
    {
        CullStats                         stats;
        std::vector<RE::TESObjectCELL*>   cells;
        CollectCells(a_center, a_radius, cells);
        stats.cells = static_cast<std::uint32_t>(cells.size());
        const float r2 = a_radius * a_radius;
        bool        loggedSample = false;

        for (auto* cell : cells) {
            auto* extra = cell->extraList.GetByType<RE::ExtraCellGrassData>();
            if (!extra) {
                continue;
            }
            auto* coords = cell->GetCoordinates();
            if (!coords) {
                continue;
            }
            const float originX = static_cast<float>(kCellsPerOrigin * (coords->cellX / kCellsPerOrigin)) * kCellSize;
            const float originY = static_cast<float>(kCellsPerOrigin * (coords->cellY / kCellsPerOrigin)) * kCellSize;

            for (auto* handle : extra->grassHandles) {
                if (!handle || !handle->triShape) {
                    continue;
                }
                auto& rd = handle->triShape->GetMultiStreamTrishapeRuntimeData();
                const auto shorts = rd.instanceSize ? rd.instanceSize / 2 : 16u;  // instanceSize in bytes
                if (shorts != 16) {
                    if (!loggedSample) {
                        logger::warn("Grass: unexpected instanceSize {} bytes, skipping shape", rd.instanceSize);
                        loggedSample = true;
                    }
                    continue;
                }
                for (const auto idx : handle->instanceGroupIndicies) {
                    if (idx >= rd.instanceGroups.size()) {
                        continue;
                    }
                    auto* group = rd.instanceGroups[idx];
                    if (!group || !group->vertexBuffer) {
                        continue;
                    }
                    // Cheap AABB reject (group bound is world-space center + half-size).
                    const float dx = std::max(0.0f, std::abs(group->center.x - a_center.x) - group->size.x);
                    const float dy = std::max(0.0f, std::abs(group->center.y - a_center.y) - group->size.y);
                    if (dx * dx + dy * dy > r2) {
                        continue;
                    }
                    ++stats.groupsNear;
                    auto* vb = group->vertexBuffer;
                    if (!vb->m_data) {
                        ++stats.noCpuCopy;
                        continue;
                    }
                    auto*      data = static_cast<std::uint16_t*>(vb->m_data);
                    const auto count = std::min<std::size_t>(group->instanceCount, vb->byteWidth / 32);
                    bool       changed = false;
                    for (std::size_t i = 0; i < count; ++i) {
                        auto* inst = data + i * 16;
                        if (!loggedSample && Settings::Get().verboseLog) {
                            logger::info("Grass sample: cell ({},{}) group center ({:.0f},{:.0f}) inst0 world ({:.0f},{:.0f},{:.0f}) pad [{:04X} {:04X}]",
                                coords->cellX, coords->cellY, group->center.x, group->center.y,
                                HalfToFloat(inst[0]) + originX, HalfToFloat(inst[1]) + originY, HalfToFloat(inst[2]), inst[14], inst[15]);
                            loggedSample = true;
                        }
                        if (a_restore) {
                            if (inst[15] == kMarker) {
                                inst[2] = FloatToHalf(HalfToFloat(inst[2]) + kSink);
                                inst[15] = 0;
                                ++stats.restored;
                                changed = true;
                            }
                            continue;
                        }
                        if (inst[15] == kMarker) {
                            continue;  // already culled
                        }
                        if (inst[15] != 0) {
                            ++stats.paddingNonZero;  // halfword is in use by this data; do not touch it
                            continue;
                        }
                        const float x = HalfToFloat(inst[0]) + originX - a_center.x;
                        const float y = HalfToFloat(inst[1]) + originY - a_center.y;
                        if (x * x + y * y <= r2) {
                            inst[2] = FloatToHalf(HalfToFloat(inst[2]) - kSink);
                            inst[15] = kMarker;
                            ++stats.culled;
                            changed = true;
                        }
                    }
                    if (changed) {
                        Upload(vb, stats);
                    }
                }
            }
        }

        if (!a_restore && stats.groupsNear) {
            if (stats.immutable || stats.noCpuCopy == stats.groupsNear) {
                g_verdict = "NOT FEASIBLE on this setup (no CPU copy or immutable GPU buffer)";
            } else if (stats.culled || stats.paddingNonZero == 0) {
                g_verdict = "FEASIBLE: instances moved and GPU buffers updated";
            } else {
                g_verdict = "UNCERTAIN: padding halfword in use, nothing culled";
            }
        }
        if (stats.culled || stats.restored || stats.noCpuCopy || stats.immutable || stats.uploadFailed || stats.paddingNonZero) {
            logger::info("Grass {}: cells {} groupsNear {} culled {} restored {} noCpu {} immutable {} uploadFail {} padInUse {} -> {}",
                a_restore ? "restore" : "cull", stats.cells, stats.groupsNear, stats.culled, stats.restored,
                stats.noCpuCopy, stats.immutable, stats.uploadFailed, stats.paddingNonZero, g_verdict);
            logger::info("Grass upload: {} buffer updates via the buffer's own device context (usage {})", stats.uploads, stats.lastUsage);
        }
        return stats;
    }

    namespace
    {
        // 0.3.1: 0.3.0 removed each group and added a filtered copy, but the new copy came back at a NEW index
        // while Community Shaders' grass path (hooked on the shape's AddGroup) keeps drawing its capture of the
        // OLD index, so nothing changed on screen. Technique learned from SkyBuild (no code copied): edit the
        // group's instances in place at the same index, then ask the shape to "add" that group again; our
        // detour on the native AddGroup (ID 76323) answers that one call with the existing index without
        // inserting anything, so whatever wraps AddGroup re-captures the edited group where it already was.
        struct RefreshKey
        {
            const void*   shape{ nullptr };
            std::uint32_t index{ 0 };
        };
        thread_local RefreshKey t_refresh;
        using AddGroupFn = std::uint32_t (*)(RE::BSMultiStreamInstanceTriShape*, std::uint32_t, std::uint16_t*, std::uint32_t, float);
        AddGroupFn g_addGroup = nullptr;
        std::uint32_t g_refreshes = 0;

        std::uint32_t AddGroupThunk(RE::BSMultiStreamInstanceTriShape* a_this, std::uint32_t a_num, std::uint16_t* a_data, std::uint32_t a_stride, float a_arg4)
        {
            if (a_this && a_this == t_refresh.shape) {
                ++g_refreshes;
                return t_refresh.index;
            }
            return g_addGroup(a_this, a_num, a_data, a_stride, a_arg4);
        }

        void Refresh(RE::BSMultiStreamInstanceTriShape* a_shape, std::uint32_t a_index, std::uint32_t a_count, std::uint16_t* a_data)
        {
            if (!g_addGroup || !a_count) {
                return;
            }
            t_refresh = { a_shape, a_index };
            a_shape->AddGroup(a_count, *a_data, 16, 0.0f);  // virtual: through any wrapper, then our detour
            t_refresh = {};
        }
    }

    bool InstallGrassHook()
    {
        REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(74595, 76323) };
        const auto                      addr = target.address();
        // mov rax,rsp / push rsi / push rdi: position-independent, so the 5 bytes run unchanged from the gateway.
        constexpr std::array<std::uint8_t, 5> kPrologue{ 0x48, 0x8B, 0xC4, 0x56, 0x57 };
        if (std::memcmp(reinterpret_cast<const void*>(addr), kPrologue.data(), kPrologue.size()) != 0) {
            const auto* b = reinterpret_cast<const std::uint8_t*>(addr);
            logger::error("Grass hook: AddGroup prologue is {:02X} {:02X} {:02X} {:02X} {:02X}, not the 1.7.104 one; grass edits stay in the engine buffer only",
                b[0], b[1], b[2], b[3], b[4]);
            return false;
        }
        SKSE::AllocTrampoline(64);
        auto& tr = SKSE::GetTrampoline();
        auto* gw = static_cast<std::uint8_t*>(tr.allocate(kPrologue.size() + 14));
        std::memcpy(gw, kPrologue.data(), kPrologue.size());
        gw[5] = 0xFF;
        gw[6] = 0x25;
        const std::uint32_t zero = 0;
        std::memcpy(gw + 7, &zero, 4);
        const std::uint64_t resume = addr + kPrologue.size();
        std::memcpy(gw + 11, &resume, 8);
        g_addGroup = reinterpret_cast<AddGroupFn>(gw);
        tr.write_branch<5>(addr, AddGroupThunk);
        logger::info("Grass hook: native AddGroup detoured at +{:X} (same-index refresh for Community Shaders grass)", addr - REL::Module::get().base());
        return true;
    }

    namespace
    {
        struct Regrouped
        {
            RE::FormID                                       cell{ 0 };
            RE::CellGrassData*                               handle{ nullptr };
            RE::NiPointer<RE::BSMultiStreamInstanceTriShape> shape;
            std::uint32_t                                    slot{ 0 };     // position in handle->instanceGroupIndicies
            std::uint32_t                                    index{ 0 };    // group index now in the shape
            std::vector<std::uint16_t>                       original;      // original instances (16 halfwords each)
            std::uint32_t                                    removed{ 0 }, moved{ 0 };
        };
        std::optional<Terrain::Footprint> g_grassFp;
        std::vector<Regrouped>            g_regrouped;

        bool HandleAlive(const Regrouped& a_r)
        {
            auto* cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(a_r.cell);
            auto* extra = cell && cell->IsAttached() ? cell->extraList.GetByType<RE::ExtraCellGrassData>() : nullptr;
            if (!extra) {
                return false;
            }
            for (auto* h : extra->grassHandles) {
                if (h == a_r.handle) {
                    return h->triShape.get() == a_r.shape.get() && a_r.slot < h->instanceGroupIndicies.size() && h->instanceGroupIndicies[a_r.slot] == a_r.index;
                }
            }
            return false;
        }

        bool Known(const RE::CellGrassData* a_h, std::uint32_t a_slot)
        {
            return std::ranges::any_of(g_regrouped, [&](const Regrouped& r) { return r.handle == a_h && r.slot == a_slot; });
        }

        std::size_t RegroupCells(const Terrain::Footprint& a_fp)
        {
            const float reach = *std::max_element(a_fp.outline.begin(), a_fp.outline.end()) + 16.0f + a_fp.ramp;
            std::vector<RE::TESObjectCELL*> cells;
            CollectCells(a_fp.center, reach, cells);
            std::size_t groups = 0, removed = 0, moved = 0;
            bool        sampled = false;
            for (auto* cell : cells) {
                auto* extra = cell->extraList.GetByType<RE::ExtraCellGrassData>();
                if (!extra) {
                    continue;
                }
                for (auto* handle : extra->grassHandles) {
                    auto* shape = handle ? handle->triShape.get() : nullptr;
                    if (!shape) {
                        continue;
                    }
                    auto& rd = shape->GetMultiStreamTrishapeRuntimeData();
                    if (rd.instanceSize && rd.instanceSize != 32) {
                        continue;
                    }
                    const auto base = shape->world.translate;
                    for (std::uint32_t slot = 0; slot < handle->instanceGroupIndicies.size(); ++slot) {
                        const auto idx = handle->instanceGroupIndicies[slot];
                        if (idx >= rd.instanceGroups.size() || Known(handle, slot)) {
                            continue;
                        }
                        auto* group = rd.instanceGroups[idx];
                        if (!group || !group->vertexBuffer || !group->vertexBuffer->m_data || !group->instanceCount) {
                            continue;
                        }
                        const float dx = std::max(0.0f, std::abs(group->center.x - a_fp.center.x) - group->size.x);
                        const float dy = std::max(0.0f, std::abs(group->center.y - a_fp.center.y) - group->size.y);
                        if (dx * dx + dy * dy > reach * reach) {
                            continue;
                        }
                        const auto  count = std::min<std::size_t>(group->instanceCount, group->vertexBuffer->byteWidth / 32);
                        const auto* src = static_cast<const std::uint16_t*>(group->vertexBuffer->m_data);
                        Regrouped   r;
                        r.cell = cell->GetFormID();
                        r.handle = handle;
                        r.shape.reset(shape);
                        r.slot = slot;
                        r.original.assign(src, src + count * 16);
                        auto* dst = static_cast<std::uint16_t*>(group->vertexBuffer->m_data);
                        for (std::size_t i = 0; i < count; ++i) {
                            auto*       io = dst + i * 16;
                            const float x = HalfToFloat(io[0]) + base.x, y = HalfToFloat(io[1]) + base.y, z = HalfToFloat(io[2]) + base.z;
                            if (!sampled && Settings::Get().verboseLog) {
                                logger::info("Grass sample: group ({:.0f},{:.0f}) inst ({:.0f},{:.0f},{:.0f})", group->center.x, group->center.y, x, y, z);
                                sampled = true;
                            }
                            float      w = 0;
                            const auto nz = Terrain::Shaped(a_fp, x, y, z, &w);
                            if (w >= 0.999f) {
                                io[2] = FloatToHalf(z - kSink - base.z);  // under the floor: sink it out of sight
                                ++r.removed;
                            } else if (std::abs(nz - z) > 1.0f) {
                                io[2] = FloatToHalf(nz - base.z);  // follow the blended ground
                                ++r.moved;
                            }
                        }
                        if (!r.removed && !r.moved) {
                            continue;
                        }
                        CullStats us;
                        Upload(group->vertexBuffer, us);
                        Refresh(shape, idx, static_cast<std::uint32_t>(count), dst);
                        r.index = idx;
                        ++groups;
                        removed += r.removed;
                        moved += r.moved;
                        g_regrouped.push_back(std::move(r));
                    }
                }
            }
            if (groups) {
                logger::info("Grass: edited {} groups in place in {} cells: {} instances sunk under the floor, {} moved onto the shaped ground; {} same-index refreshes{}",
                    groups, cells.size(), removed, moved, g_refreshes, g_addGroup ? "" : " (hook not installed: engine buffer only)");
            }
            return groups;
        }
    }

    std::size_t RegroupGrass(const Terrain::Footprint& a_fp)
    {
        RestoreGrass();
        g_grassFp = a_fp;
        return RegroupCells(a_fp);
    }

    void TickGrass(const Terrain::Footprint& a_fp)
    {
        if (!g_grassFp) {
            g_grassFp = a_fp;
        }
        std::erase_if(g_regrouped, [](const Regrouped& r) { return !HandleAlive(r); });  // unloaded: the game rebuilds it original
        RegroupCells(*g_grassFp);
    }

    std::size_t RestoreGrass()
    {
        std::size_t back = 0, gone = 0;
        for (auto it = g_regrouped.rbegin(); it != g_regrouped.rend(); ++it) {
            auto& r = *it;
            if (!HandleAlive(r)) {
                ++gone;
                continue;
            }
            auto& rd = r.shape->GetMultiStreamTrishapeRuntimeData();
            auto* group = r.index < rd.instanceGroups.size() ? rd.instanceGroups[r.index] : nullptr;
            if (!group || !group->vertexBuffer || !group->vertexBuffer->m_data) {
                ++gone;
                continue;
            }
            const auto n = std::min<std::size_t>(r.original.size(), group->vertexBuffer->byteWidth / 2);
            auto*      dst = static_cast<std::uint16_t*>(group->vertexBuffer->m_data);
            std::copy_n(r.original.begin(), n, dst);
            CullStats us;
            Upload(group->vertexBuffer, us);
            Refresh(r.shape.get(), r.index, static_cast<std::uint32_t>(n / 16), dst);
            ++back;
        }
        if (back || gone) {
            logger::info("Grass: restored {} groups with their original instances ({} had unloaded and come back original)", back, gone);
        }
        g_regrouped.clear();
        g_grassFp.reset();
        return back;
    }
}
