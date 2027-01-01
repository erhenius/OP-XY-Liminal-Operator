#pragma once
#include <opxy/core/Types.hpp>

/// @file Private SDK 2 final-note API. Use only in the serialized sending context.
/// The service copies callback pointers on attach. Events and buffers are borrowed
/// for one synchronous call. The service never hands a queue handle to a client.
namespace liminal::delivery {
using opxy::u8;
using opxy::u32;
constexpr u32 version=1;
enum class Role : u8 { Observe, Transform };
enum class Origin : u8 { Unknown, Keyboard, Midi };
enum class Kind : u8 { Attack, Release, Clear };
/// A resolved note after any player. A clear has only a track. A release has a tag.
/// Tracks are 0..7, keys and velocities 0..127. Zero velocity acts as a release.
struct Event {
    Kind kind;
    u8 track, key, velocity;
    u32 packed;
    u8 manual, fifth, tag;
    Origin origin;
};
/// One routing client may serve multiple selected tools. No blocking, allocation,
/// registration or nested dispatch from a callback. Delta is in 1920 PPQN ticks.
struct Client {
    u32 abi;
    Role role;
    void (*clock)(u32 delta,bool stop,bool acquire);
    bool (*event)(const Event&); ///< Only a transformer may replace a gate. Clears always pass.
    void (*close)(); ///< Release pending copies before the owner disappears.
    void (*listen)(u32 track,u32 key); ///< Optional physical-key editing.
};
using Lease=u32;
/// Return a unique nonzero lease or zero on conflict, exhaustion or invalid input.
[[nodiscard]] Lease attach(Client);
/// Close the client and drain remaining releases. Return false on stale or busy calls.
[[nodiscard]] bool detach(Lease);
/// A frontend may borrow its session only while the matching lease is idle.
bool idle(Lease);
/// Reserve one generated key in the owning callback. Size is 8, 16 or 20 bytes.
/// False means no send. True records a release obligation, without promising a DSP voice.
[[nodiscard]] bool attack(Lease,const u8* payload,u32 size);
/// Release a previously reserved track and key once. Valid through close.
void release(Lease,u32 track,u32 key);
/// Submit a validated 13-byte voice fade notice during a transformer callback.
void fade(Lease,const u8 (&payload)[13]);
} // namespace liminal::delivery
