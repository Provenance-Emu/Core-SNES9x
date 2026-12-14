// Boots a generated SNES program through the Snes9x API, as Provenance's bridge
// does, and checks video, audio and save states.
#include <libsnes9x/snes9x.h>
#include <libsnes9x/memmap.h>
#include <libsnes9x/apu/apu.h>
#include <libsnes9x/gfx.h>
#include <libsnes9x/ppu.h>
#include <libsnes9x/controls.h>
#include <libsnes9x/display.h>
#include <libsnes9x/snapshot.h>
#include <libsnes9x/conffile.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// CMemory::RAM is the 128 KiB work RAM array itself, so sizeof covers all of it.
static_assert(sizeof(Memory.RAM) == 0x20000, "work RAM is an inline array");

static void fail(int code, const char *what) {
    fprintf(stderr, "smoke: %s\n", what);
    exit(code);
}

// The frontend side of the API; Provenance's bridge implements these.
void S9xExit() { fail(20, "S9xExit"); }
void S9xMessage(int, int, const char *message) { fprintf(stderr, "snes9x: %s\n", message); }
void S9xSyncSpeed() {}
bool8 S9xInitUpdate() { return TRUE; }
bool8 S9xContinueUpdate(int, int) { return TRUE; }
void S9xSetPalette() {}
void S9xAutoSaveSRAM() {}
void S9xToggleSoundChannel(int) {}
bool8 S9xOpenSoundDevice() { return TRUE; }
const char *S9xStringInput(const char *) { return nullptr; }
std::string S9xGetDirectory(enum s9x_getdirtype) { return "/tmp"; }
std::string S9xGetFilenameInc(std::string, enum s9x_getdirtype) { return "/tmp/snes9x-smoke"; }
const char *S9xChooseFilename(bool8) { return nullptr; }
const char *S9xChooseMovieFilename(bool8) { return nullptr; }
bool8 S9xOpenSnapshotFile(const char *, bool8, STREAM *) { return FALSE; }
void S9xCloseSnapshotFile(STREAM) {}
bool8 S9xDoScreenshot(int, int) { return FALSE; }
bool S9xPollButton(uint32, bool *pressed) { *pressed = false; return true; }
bool S9xPollPointer(uint32, int16 *x, int16 *y) { *x = *y = 0; return true; }
bool S9xPollAxis(uint32, int16 *value) { *value = 0; return true; }
void S9xHandlePortCommand(s9xcommand_t, int16, int16) {}
void S9xExtraUsage() {}
void S9xParseArg(char **, int &, int) {}
void S9xParsePortConfig(ConfigFile &, int) {}

// The frame Snes9x finished, copied out of GFX.Screen.
static std::vector<uint16> frame;
static int frame_width, frame_height;
static bool frame_delivered;

bool8 S9xDeinitUpdate(int width, int height) {
    if (width < 256 || height < 224) fail(5, "the frame is too small");
    frame_width = width;
    frame_height = height;
    frame.resize(size_t(width) * height);
    const size_t row = GFX.Pitch / sizeof(uint16);
    for (int y = 0; y < height; y++)
        memcpy(&frame[size_t(y) * width], GFX.Screen + y * row, size_t(width) * 2);
    frame_delivered = true;
    return TRUE;
}

static const int sample_rate = 48000;
static size_t frame_samples;
static int16 sample_min, sample_max;

static void samples_available(void *) {
    const int count = S9xGetSampleCount();  // left and right, interleaved
    std::vector<int16> buffer(count);
    S9xMixSamples(reinterpret_cast<uint8 *>(buffer.data()), count);
    frame_samples += count / 2;
    for (int16 s : buffer) {
        if (s < sample_min) sample_min = s;
        if (s > sample_max) sample_max = s;
    }
}

// Full-brightness CGRAM red ($001F) in RGB565.
static const uint16 red = 0xF800;

static void expect_red() {
    for (uint16 p : frame)
        if (p != red) fail(5, "the backdrop is not red");
}

static void run_frame() {
    frame_samples = 0;
    sample_min = INT16_MAX;
    sample_max = INT16_MIN;
    frame_delivered = false;
    S9xMainLoop();
    if (!frame_delivered) fail(5, "S9xMainLoop sent no frame");
}

// A 32 KB LoROM. The program sets backdrop colour 0 to red, turns the display on,
// then counts at $7E:0010 forever.
static std::vector<uint8> build_rom() {
    std::vector<uint8> rom(0x8000, 0);
    static const uint8 program[] = {
        0x78,                    // sei
        0xA9, 0x00, 0x8D, 0x21, 0x21,  // lda #0 : sta $2121 (CGRAM address 0)
        0xA9, 0x1F, 0x8D, 0x22, 0x21,  // lda #$1F : sta $2122 (red, low byte)
        0xA9, 0x00, 0x8D, 0x22, 0x21,  // lda #0 : sta $2122 (high byte)
        0xA9, 0x0F, 0x8D, 0x00, 0x21,  // lda #$0F : sta $2100 (display on, full brightness)
        0xEE, 0x10, 0x00,        // loop: inc $0010
        0x80, 0xFB,              // bra loop
    };
    memcpy(rom.data(), program, sizeof(program));
    memcpy(&rom[0x7FC0], "PROVENANCE SMOKE     ", 21);
    rom[0x7FD5] = 0x20;  // LoROM
    rom[0x7FD7] = 0x07;  // 1 Mbit, the smallest size the header names; Snes9x mirrors the 32 KB
    rom[0x7FD9] = 0x01;  // North America (NTSC)
    rom[0x7FDA] = 0x33;
    for (int vector : {0x7FEA, 0x7FFA, 0x7FFC, 0x7FFE}) {  // NMI, emulation NMI, reset, IRQ
        rom[vector] = 0x00;
        rom[vector + 1] = 0x80;
    }
    rom[0x7FDC] = 0xFF; rom[0x7FDD] = 0xFF;  // complement placeholder, summed as $1FE
    unsigned sum = 0;
    for (uint8 b : rom) sum += b;
    const uint16 checksum = sum & 0xFFFF;
    rom[0x7FDE] = checksum & 0xFF;
    rom[0x7FDF] = checksum >> 8;
    rom[0x7FDC] = ~checksum & 0xFF;
    rom[0x7FDD] = (~checksum >> 8) & 0xFF;
    return rom;
}

int main() {
    memset(&Settings, 0, sizeof(Settings));
    Settings.SoundSync = true;
    Settings.SixteenBitSound = true;
    Settings.Stereo = true;
    Settings.SoundPlaybackRate = sample_rate;
    Settings.SoundInputRate = 31950;
    Settings.Transparency = true;
    Settings.InterpolationMethod = DSP_INTERPOLATION_GAUSSIAN;
    Settings.OneClockCycle = ONE_CYCLE;
    Settings.OneSlowClockCycle = SLOW_ONE_CYCLE;
    Settings.TwoClockCycles = TWO_CYCLES;
    Settings.SuperFXClockMultiplier = 100;
    Settings.MaxSpriteTilesPerLine = 34;
    Settings.HDMATimingHack = 100;
    Settings.BlockInvalidVRAMAccessMaster = true;
    Settings.DontSaveOopsSnapshot = true;

    if (!Memory.Init() || !S9xInitAPU()) fail(2, "Memory.Init or S9xInitAPU failed");
    if (!S9xInitSound(100)) fail(2, "S9xInitSound failed");
    S9xSetSamplesAvailableCallback(samples_available, nullptr);
    if (!S9xGraphicsInit()) fail(2, "S9xGraphicsInit failed");
    S9xUnmapAllControls();

    const std::vector<uint8> rom = build_rom();
    if (!Memory.LoadROMMem(rom.data(), uint32(rom.size()), "smoke.sfc")) fail(3, "LoadROMMem failed");
    if (Settings.PAL) fail(3, "the NTSC cartridge loaded as PAL");

    size_t total = 0;
    for (int i = 0; i < 60; i++) {
        run_frame();
        if (i >= 2 && frame_samples == 0) fail(6, "a frame had no audio");
        if (frame_samples && (sample_min != 0 || sample_max != 0)) fail(7, "the silent APU made noise");
        if (i >= 1) expect_red();
        total += frame_samples;
    }
    const double seconds = 60.0 / 60.0988;
    if (total < sample_rate * seconds * 0.97 || total > sample_rate * seconds * 1.03)
        fail(6, "60 frames do not match the sample rate");

    // A state saved now must replay the next frames' video and RAM exactly.
    const uint32 state_size = S9xFreezeSize();
    std::vector<uint8> state(state_size);
    if (!state_size || !S9xFreezeGameMem(state.data(), state_size)) fail(8, "S9xFreezeGameMem failed");
    std::vector<uint8> saved_ram(Memory.RAM, Memory.RAM + sizeof(Memory.RAM));
    struct Snapshot { int width, height; std::vector<uint16> pixels; std::vector<uint8> ram; };
    std::vector<Snapshot> expected;
    bool counted = false;
    for (int i = 0; i < 10; i++) {
        run_frame();
        expect_red();
        expected.push_back({frame_width, frame_height, frame,
                            std::vector<uint8>(Memory.RAM, Memory.RAM + sizeof(Memory.RAM))});
        counted |= memcmp(&expected.back().ram[0x10], &saved_ram[0x10], 1) != 0;
    }
    if (!counted) fail(14, "the program's counter at $7E:0010 never changed");

    // Black out the backdrop and see it, so replay has to restore the red.
    Memory.RAM[0x100] = ~saved_ram[0x100];
    S9xSetPPU(0x00, 0x2121);  // as the program does, through the PPU registers
    S9xSetPPU(0x00, 0x2122);
    S9xSetPPU(0x00, 0x2122);
    run_frame();
    for (uint16 p : frame)
        if (p != 0) fail(10, "the backdrop did not turn black");

    if (S9xUnfreezeGameMem(state.data(), state_size) != SUCCESS) fail(9, "S9xUnfreezeGameMem failed");
    if (memcmp(Memory.RAM, saved_ram.data(), saved_ram.size()) != 0) fail(11, "loading the state did not restore RAM");
    for (const Snapshot &snapshot : expected) {
        run_frame();
        if (frame_width != snapshot.width || frame_height != snapshot.height) fail(12, "replayed frame size differs");
        if (frame != snapshot.pixels) fail(12, "replayed video differs");
        if (memcmp(Memory.RAM, snapshot.ram.data(), snapshot.ram.size()) != 0) fail(13, "replayed RAM differs");
    }

    S9xGraphicsDeinit();
    S9xDeinitAPU();
    Memory.Deinit();
    puts("smoke: ok");
    return 0;
}
