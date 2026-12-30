// Included by the PC version of GSparticle.cpp after its bank type and GSmem declarations.
#include <climits>

extern "C" u32 GSmemGetCurrentHeap(void);
extern "C" void* GSmemAllocHeap(s32 heap, u32 bytes);
extern "C" void GSmemFreeHeap(s32 heap, void* data);

extern "C" { s32 PortXD_ParticleBankHeap; }

static constexpr s32 kBanksPerPage = 32;
static _GSparticleBank** particleBankPages;
static s32 particleBankCount;

static _GSparticleBank* particleBankAt(s32 index) {
    return &particleBankPages[index / kBanksPerPage][index % kBanksPerPage];
}

static bool growParticleBankPages() {
    if (particleBankCount > INT_MAX - kBanksPerPage) {
        return false;
    }
    const s32 page = particleBankCount / kBanksPerPage;
    auto** pages = static_cast<_GSparticleBank**>(GSmemAllocHeap(
        PortXD_ParticleBankHeap, (page + 1) * sizeof(*particleBankPages)));
    if (!pages) {
        return false;
    }
    // Bank pointers are stored by other native game modules. Growing the page index
    // must not move any of the bank objects.
    auto* banks = static_cast<_GSparticleBank*>(GSmemAllocHeap(
        PortXD_ParticleBankHeap, kBanksPerPage * sizeof(_GSparticleBank)));
    if (!banks) {
        GSmemFreeHeap(PortXD_ParticleBankHeap, pages);
        return false;
    }
    for (s32 i = 0; i < kBanksPerPage; ++i) {
        banks[i] = {};
        banks[i].id = particleBankCount + i;
    }
    for (s32 i = 0; i < page; ++i) {
        pages[i] = particleBankPages[i];
    }
    if (particleBankPages) {
        GSmemFreeHeap(PortXD_ParticleBankHeap, particleBankPages);
    }
    pages[page] = banks;
    particleBankPages = pages;
    particleBankCount += kBanksPerPage;
    return true;
}

static _GSparticleBank* allocateParticleBank() {
    for (s32 i = 0; i < particleBankCount; ++i) {
        auto* bank = particleBankAt(i);
        if (!bank->active) {
            return bank;
        }
    }
    const s32 firstNewBank = particleBankCount;
    return growParticleBankPages() ? particleBankAt(firstNewBank) : nullptr;
}
