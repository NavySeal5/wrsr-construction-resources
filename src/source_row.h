// The stubs in source_row.asm and the data that they use.
#pragma once

extern "C" {

// The hooks jump to these. They are not functions that C++ can call.
void sourceRowTextStub();
void sourceRowClickStub();
void sourceRowLoadStub();

// Jump targets in the game. Set them before the hooks.
inline void* sourceRowTextResume = nullptr;   // 7AF5FF
inline void* sourceRowClickNative = nullptr;  // 1F087B
inline void* sourceRowClickClass16 = nullptr; // 1F08D2
inline void* sourceRowClickClass17 = nullptr; // 1F08C9
inline void* sourceRowClickAccept = nullptr;  // 1F0C59
inline void* sourceRowClickReject = nullptr;  // 1F0D0B
inline void* sourceRowLoadResume = nullptr;   // 215829

// The texts of the additional rows. The text stub reads them. The assembly uses a size of 16 bytes.
struct SourceRowText {
    int slotClass;
    int textId;       // Resource name.
    int buildingText; // Type of the source building.
    int padding;
};
inline SourceRowText sourceRowTexts[64] = {};
inline int sourceRowTextCount = 0;

// The click stub calls this.
bool acceptsSourceRow(void* world, void* building, int slotClass) noexcept;
// The load stub calls this. True when the game must make the slot list of the building again.
bool sourceRowsDiffer(const void* building) noexcept;
}
