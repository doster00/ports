// Thread "grava": a do jogo anota cada desenho (o que mudou no estado, cabecalhos dos recursos) e segue; juntar desenhos em lotes, conferir texturas e montar comandos
// acontece em outro nucleo. A memoria de vertices e texturas e lida depois, como a placa do Xbox faz, e as travas da biblioteca esperam por isso.
// Desenho do projeto XboxXBERecomp (gpu/render_thread.cpp, MIT, TGP482), reduzido ao que o Fable usa. HP_GRAVA=0 faz tudo na thread do jogo.
#include <pthread.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>
#include "core/log.h"
#include "gpu/simple_dirty.h"
#include "gpu/texture.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "relay.h"
#include "fixo.h"
#include "visib.h"
namespace app { extern uint32_t g_fade; }
namespace gles { void OffGuestCore(); std::atomic<uint64_t> g_relay_wait_ns{0}, g_relay_idle_ns{0}; }
namespace gpu {
namespace {
using Clock = std::chrono::steady_clock;
uint64_t Ns(Clock::time_point t) { return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - t).count()); }
constexpr uint32_t kHeaderBytes = 20, kHeaderSlot = 32, kHeaderRing = 1u << 20, kBatch = 48;
enum class Op : uint8_t { Draw, Clear, Present };
struct Cmd {
    Op op; uint8_t up = 0; uint16_t ord = 0; int8_t force = -1; uint8_t fade = 0; int32_t vs = -1, ps = -1;
    uint32_t a = 0, b = 0, c = 0, d = 0, frame = 0; float f = 0; uint32_t state = 0, state_n = 0, data = 0, data_n = 0; const uint8_t* ip = nullptr; uint64_t marks = 0; Surface s1;
};
struct Batch { uint64_t id = 0; std::vector<Cmd> cmds; std::vector<uint8_t> bytes; std::vector<std::shared_ptr<VertexShader>> vs; std::vector<std::shared_ptr<PixelShader>> ps; };

class Relay final : public Backend {
public:
    explicit Relay(std::unique_ptr<Backend> inner) : inner_(std::move(inner)) {
        const char* e = getenv("HP_GRAVA"); on_ = !e || atoi(e); copy_ix_ = e && atoi(e) == 2; if (!on_) return;
        ring_ = mem::AllocSystem(kHeaderRing, 64); mem::LeaveOut(kHeaderRing); cur_ = NewBatch(); std::thread([this] { Run(); }).detach();
    }
    bool Init(uint32_t w, uint32_t h) override { return inner_->Init(w, h); }
    void Draw(const State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* ip) override {
        if (g_skip) return;
        if (!on_) { Here(); inner_->Draw(s, prim, start, count, ip); return; }
        Cmd& c = Add(Op::Draw, s); c.a = prim; c.b = start; c.c = count; c.up = g_up; c.ip = ip;
        if (ip && (g_up || copy_ix_)) { c.data = Put(ip, size_t(count) * 2); c.data_n = count * 2; c.ip = nullptr; }
        for (uint32_t t : s.textures) Use(t); for (uint32_t t : s.palettes) Use(t); for (int i = 0; i < 4; i++) Use(s.streams[i].vb);
        draws_++; if (cur_->cmds.size() >= kBatch) Submit();
    }
    void Clear(const State& s, uint32_t count, const uint8_t* rects, uint32_t flags, uint32_t color, float z, uint32_t st) override {
        if (g_skip) return;
        if (!on_) { Here(); inner_->Clear(s, count, rects, flags, color, z, st); return; }
        Cmd& c = Add(Op::Clear, s); c.a = count; c.b = flags; c.c = color; c.d = st; c.f = z; if (count && rects) { c.data = Put(rects, size_t(count) * 16); c.data_n = count * 16; }
    }
    void Copy(const Surface& a, const Surface& b, uint32_t n, uint32_t r, uint32_t p, float x, float y) override { Idle(); inner_->Copy(a, b, n, r, p, x, y); }
    void Present(const Surface& front) override {
        if (g_skip) { Idle(); Here(); inner_->Present(front); return; }
        vis::g.frame++; vis::g.ord = 0; for (auto& x : vis::g.res[vis::g.frame % vis::kFr]) x.store(0, std::memory_order_relaxed);
        if (!on_) { Here(); inner_->Present(front); return; }
        cur_->cmds.emplace_back(Cmd{Op::Present}); Cmd& c = cur_->cmds.back(); c.s1 = front; c.s1.header = 0; c.frame = vis::g.frame; c.marks = DirtyMarks();
        uint64_t id = Submit(); Wait(draws_ < 4 ? id : last_);  // filme e carga: a imagem esta na RAM e o jogo ja vai escrever a seguinte por cima
        last_ = id; draws_ = 0;
    }
    void Sync(uint32_t a, uint32_t b) override { inner_->Sync(a, b); }
    void SyncLate(uint32_t a) override { inner_->SyncLate(a); }
    void GetReport(uint32_t r) override { inner_->GetReport(r); }
    void Flush() override {}
    void SetGamma(const uint8_t*) override {}
    uint32_t Fence() override { return on_ ? uint32_t(cur_->id) : inner_->Fence(); }
    bool FencePending(uint32_t f) override { return on_ && f > done_.load(); }
    void WaitFence(uint32_t f) override { if (on_) Wait(f); }
    bool Busy(uint32_t r) override { if (!on_) return false; auto it = last_use_.find(r); return it != last_use_.end() && it->second > done_.load(); }
    void WaitResource(uint32_t r) override { if (!on_) return; auto it = last_use_.find(r); if (it != last_use_.end()) Wait(it->second); }

private:
    void Here() { auto& i = gles::in; i.epoch = g_vsc_epoch; i.fade = app::g_fade; i.ord = vis::g.ord; i.frame = vis::g.frame; i.force = vis::g.force; i.up = g_up; i.marks = DirtyMarks(); }
    void Idle() { if (on_) Wait(Submit()); }
    Batch* NewBatch() { Batch* b; { std::lock_guard l(m_); if (free_.empty()) b = new Batch; else { b = free_.back(); free_.pop_back(); } } b->id = ++next_; return b; }
    uint32_t Put(const void* p, size_t n) { auto& v = cur_->bytes; size_t at = (v.size() + 7) & ~size_t(7); v.resize(at + n); memcpy(v.data() + at, p, n); return uint32_t(at); }
    uint64_t Submit() { uint64_t id = cur_->id; { std::lock_guard l(m_); queue_.push_back(cur_); } cv_.notify_one(); cur_ = NewBatch(); return id; }
    void Wait(uint64_t id) {
        if (!id || done_.load() >= id) return; if (id >= cur_->id) id = Submit();
        auto t = Clock::now(); { std::unique_lock l(m_); done_cv_.wait(l, [&] { return done_.load() >= id; }); } uint64_t ns = Ns(t); gles::g_relay_wait_ns += ns; g_perf_wait_ns += ns;
    }
    void Use(uint32_t h) { if (!h) return; auto& r = uses_[(h >> 3) & 63]; if (r.first != h) r = {h, &last_use_[h]}; *r.second = cur_->id; }
    // o cabecalho como esta agora: o jogo aponta o mesmo para outro lugar antes de a captura chegar la
    uint32_t Header(uint32_t h) {
        if (!h || !ring_) return h;
        const uint32_t type = kernel::R32(h) & 0x70000; uint8_t now[kHeaderBytes] = {}; memcpy(now, kernel::HostPtr(h), type < 0x20000 || type == 0x30000 ? 12 : kHeaderBytes);
        auto& r = recent_[(h >> 3) & 63]; HeaderCopy& c = r.first == h ? *r.second : headers_[h]; r = {h, &c};
        if (c.made && !memcmp(c.bytes, now, kHeaderBytes) && pos_ - c.made < kHeaderRing / 2) return c.at;
        if (pos_ % kHeaderRing + kHeaderSlot > kHeaderRing) pos_ += kHeaderRing - pos_ % kHeaderRing;
        c.at = ring_ + uint32_t(pos_ % kHeaderRing); pos_ += kHeaderSlot; c.made = pos_; memcpy(kernel::HostPtr(c.at), now, kHeaderBytes); memcpy(c.bytes, now, kHeaderBytes); return c.at;
    }
    size_t Off(const void* p) const { return size_t(static_cast<const uint8_t*>(p) - reinterpret_cast<const uint8_t*>(&sent_)); }
    void Delta(const void* field, const void* value, uint32_t n) {
        uint8_t* sent = const_cast<uint8_t*>(static_cast<const uint8_t*>(field)); if (!memcmp(sent, value, n)) return; memcpy(sent, value, n);
        uint32_t head[2] = {uint32_t(Off(field)), n}; auto& v = cur_->bytes; size_t at = v.size(); v.resize(at + 8 + n); memcpy(v.data() + at, head, 8); memcpy(v.data() + at + 8, value, n);
    }
    void Range(const void* field, const void* now, size_t n) { for (size_t o = 0; o < n; o += 64) Delta(static_cast<const uint8_t*>(field) + o, static_cast<const uint8_t*>(now) + o, uint32_t(std::min<size_t>(64, n - o))); }
    Cmd& Add(Op op, const State& s) {
        size_t first = (cur_->bytes.size() + 7) & ~size_t(7); cur_->bytes.resize(first); Cmd c{op};
        if (!g_simple_tracked) Range(&sent_.simple, &s.simple, sizeof s.simple);
        else for (size_t w = 0; w < g_simple_dirty.size(); w++) { for (uint64_t b = g_simple_dirty[w]; b; b &= b - 1) { size_t i = (w * 64 + size_t(std::countr_zero(b))) * kSimplePiece; Delta(&sent_.simple[i], &s.simple[i], kSimplePiece * 4); } g_simple_dirty[w] = 0; }
        static const bool check = getenv("HP_MARCAS"); if (check && ((!g_rs_dirty && memcmp(&sent_.rs, &s.rs, sizeof s.rs)) || (!g_tss_dirty && memcmp(&sent_.tss, &s.tss, sizeof s.tss)))) LOG_FIRST(10, "grava: estado mudou sem marca (rs %d tss %d)", int(g_rs_dirty), int(g_tss_dirty));  // prova das marcas
        if (g_rs_dirty) Range(&sent_.rs, &s.rs, sizeof s.rs); if (g_tss_dirty) Range(&sent_.tss, &s.tss, sizeof s.tss); g_rs_dirty = g_tss_dirty = false;
        std::array<uint32_t, 4> t; for (int i = 0; i < 4; i++) t[i] = Header(s.textures[i]); Delta(&sent_.textures, &t, sizeof t); for (int i = 0; i < 4; i++) t[i] = Header(s.palettes[i]); Delta(&sent_.palettes, &t, sizeof t);
        for (int i = 0; i < 4; i++) { auto x = s.streams[i]; x.vb = Header(x.vb); Delta(&sent_.streams[i], &x, sizeof x); }
        Delta(&sent_.base_vertex, &s.base_vertex, 4);
        // pipeline fixo: programa e constantes feitos aqui; o banco de constantes do outro lado passa a ter as dele, entao o proximo programa do jogo manda tudo de novo
        const bool draw = op == Op::Draw, fix = draw && fixo::Fixed(s); const std::shared_ptr<gpu::VertexShader>* vs = draw ? &s.vs : &sent_.vs;
        if (fix) {
            uint64_t groups = 0; vs = &fixo::Make(s, fixed_, groups); size_t at = cur_->bytes.size(); for (uint64_t b = groups; b; b &= b - 1) { int i = std::countr_zero(b) * 4; Delta(&sent_.vsc[i], &fixed_[i], 64); }
            if (cur_->bytes.size() != at) sent_epoch_++; was_fixed_ = true;
        } else if (draw && was_fixed_) { was_fixed_ = false; g_vsc_dirty = (1ull << 48) - 1; epoch_ = g_vsc_epoch - 1; }
        if (draw) { uint32_t h = fix ? 1u : s.vs_handle; Delta(&sent_.vs_handle, &h, 4); }
        if (draw && !fix && epoch_ != g_vsc_epoch) { epoch_ = g_vsc_epoch; size_t at = cur_->bytes.size(); for (uint64_t b = g_vsc_dirty; b; b &= b - 1) { int i = std::countr_zero(b) * 4; Delta(&sent_.vsc[i], &s.vsc[i], 64); } g_vsc_dirty = 0; if (cur_->bytes.size() != at) sent_epoch_++; }
        Delta(&sent_.viewport, &s.viewport, sizeof s.viewport); Surface z = s.rt; z.header = Header(z.header); Delta(&sent_.rt, &z, sizeof z); z = s.zs; z.header = Header(z.header); Delta(&sent_.zs, &z, sizeof z);  // o jogo solta a superficie antes de a captura ler o tamanho
        Delta(&sent_.scissor_count, &s.scissor_count, 4); if (s.scissor_count) Range(&sent_.scissors, &s.scissors, sizeof s.scissors); Delta(&sent_.zscale, &s.zscale, 4);
        if (vs->get() != sent_.vs.get()) { sent_.vs = *vs; c.vs = int32_t(cur_->vs.size()); cur_->vs.push_back(*vs); }
        if (s.ps.get() != sent_.ps.get()) { sent_.ps = s.ps; c.ps = int32_t(cur_->ps.size()); cur_->ps.push_back(s.ps); }
        c.state = uint32_t(first); c.state_n = uint32_t(cur_->bytes.size() - first); c.ord = uint16_t(vis::g.ord); c.force = int8_t(vis::g.force); c.fade = uint8_t(app::g_fade); c.marks = DirtyMarks(); c.frame = sent_epoch_;
        cur_->cmds.push_back(c); return cur_->cmds.back();
    }

    void Run() {
        pthread_setname_np(pthread_self(), "grava"); gles::OffGuestCore();
        for (;;) {
            Batch* b; { auto t = Clock::now(); std::unique_lock l(m_); cv_.wait(l, [&] { return !queue_.empty(); }); b = queue_.front(); queue_.pop_front(); gles::g_relay_idle_ns += Ns(t); }
            for (const Cmd& c : b->cmds) {
                auto& i = gles::in; i.fade = c.fade; i.ord = c.ord; i.force = c.force; i.up = c.up; i.marks = c.marks;
                uint8_t* s = reinterpret_cast<uint8_t*>(&state_); for (const uint8_t *p = b->bytes.data() + c.state, *e = p + c.state_n; p < e;) { uint32_t h[2]; memcpy(h, p, 8); memcpy(s + h[0], p + 8, h[1]); p += 8 + h[1]; }
                if (c.vs >= 0) state_.vs = b->vs[size_t(c.vs)]; if (c.ps >= 0) state_.ps = b->ps[size_t(c.ps)];
                const uint8_t* d = c.data_n ? b->bytes.data() + c.data : nullptr;
                if (c.op == Op::Present) { i.frame = c.frame; inner_->Present(c.s1); continue; }
                i.epoch = c.frame;
                if (c.op == Op::Draw) inner_->Draw(state_, c.a, c.b, c.c, c.data_n ? d : c.ip); else inner_->Clear(state_, c.a, d, c.b, c.c, c.f, c.d);
            }
            uint64_t id = b->id; b->cmds.clear(); b->bytes.clear(); b->vs.clear(); b->ps.clear();
            { std::lock_guard l(m_); free_.push_back(b); done_.store(id); } done_cv_.notify_all();
        }
    }

    std::unique_ptr<Backend> inner_; bool on_ = true, copy_ix_ = false;
    struct HeaderCopy { uint32_t at = 0; uint64_t made = 0; uint8_t bytes[kHeaderBytes]; };
    std::unordered_map<uint32_t, HeaderCopy> headers_; std::unordered_map<uint32_t, uint64_t> last_use_; std::array<std::pair<uint32_t, HeaderCopy*>, 64> recent_{}; std::array<std::pair<uint32_t, uint64_t*>, 64> uses_{};
    uint32_t ring_ = 0, draws_ = 0, epoch_ = 0, sent_epoch_ = 1; uint64_t pos_ = 0, next_ = 0, last_ = 0; Batch* cur_ = nullptr; State sent_, state_; fixo::Consts fixed_{}; bool was_fixed_ = false;
    std::mutex m_; std::condition_variable cv_, done_cv_; std::deque<Batch*> queue_; std::vector<Batch*> free_; std::atomic<uint64_t> done_{0};
};
}  // namespace
std::unique_ptr<Backend> CreateRelay(std::unique_ptr<Backend> inner) { return std::make_unique<Relay>(std::move(inner)); }
}  // namespace gpu
