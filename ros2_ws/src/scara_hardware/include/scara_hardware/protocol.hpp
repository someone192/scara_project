#ifndef SCARA_HARDWARE_PROTOCOL_HPP_
#define SCARA_HARDWARE_PROTOCOL_HPP_

// docs/protocol.md version 0.1

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace scara_hardware
{
namespace protocol
{

constexpr uint8_t kStartByte = 0xAA;
constexpr size_t kHeaderSize = 7; // start(1) type(1) seq(4) len(1)
constexpr size_t kCrcSize = 2;
constexpr size_t kMaxPayload = 64;
constexpr size_t kMaxFrameSize = kHeaderSize + kCrcSize + kMaxPayload;
constexpr uint32_t kInterByteTimeoutMs = 50;

constexpr size_t kNumAxes = 4;
constexpr size_t kNumRange = 4;
constexpr uint16_t kRangeNoData = 0xFFFF;

constexpr size_t kCmdCyclicSize = 2 + 4 * kNumAxes;
constexpr size_t kStateCyclicSize = 4 + 1 + 1 + kNumAxes + 4 * kNumAxes + 2 * kNumRange + 1;

enum class FrameType : uint8_t
{
    CmdCyclic = 0,
    StaticCyclic = 1,
    HomingCommand = 2,
    ParamSet = 3,
    ErrorReset = 4,
    Hello = 5,
    HelloReply = 6,
    Ack = 7,
    Nack = 8,
};

constexpr uint8_t kControlEnable = 0 << 1;
constexpr uint8_t kControlSafeStop = 1 << 1;
constexpr uint8_t kControlEmergencyStop = 1 << 2;

constexpr uint8_t kAxisHomed = 1 << 0;
constexpr uint8_t kAxisMoving = 1 << 1;
constexpr uint8_t kAxisAtSwitch = 1 << 2;
constexpr uint8_t kAxisFault = 1 << 3;

enum class State : uint8_t {Idle = 0, Homing = 1, Ready = 2, Running = 3, Error = 4};

enum class ErrorCode : uint8_t
{
    None = 0,
    UnknownError = 1,
    CommTimeout = 2,
    Estop = 3,
    TargetOutOfRange = 4,
    TargetJump = 5,
    QueueOverflow = 6,
    HomingFailed = 7,
    LimitHit = 8,
};

inline void write_u16_le(uint8_t * p, uint16_t v)
{
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

inline void write_u32_le(uint8_t * p, uint16_t v)
{
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
}

inline void write_i32_le(uint8_t * p, uint16_t v)
{
    write_u32_le(p, static_cast<uint32_t>(v));
}

inline uint16_t read_u16_le(const uint8_t * p)
{
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

inline uint32_t read_u32_le(const uint8_t * p)
{
    return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1] << 8) | static_cast<uint32_t>(p[2] << 16) | static_cast<uint32_t>(p[3] << 24);
}

inline int32_t read_i32_le(const uint8_t * p)
{
    return static_cast<int32_t>(read_u32_le(p));
}

uint16_t crc16_modbus(const uint8_t * data, size_t len);

size_t encode_frame(
    FrameType type, uint32_t seq, const uint8_t * payload, size_t len, uint8_t * out, size_t out_capacity);

inline bool seq_is_newer(uint32_t a, uint32_t b)
{
    return static_cast<int32_t>(a - b) > 0;
}

struct Frame
{
    FrameType type{FrameType::CmdCyclic};
    uint32_t seq{0};
    uint8_t len{0};
    std::array<uint8_t, kMaxPayload> payload{};
};

class FrameParser
{
public:
    struct Stats
    {
        uint32_t frame_ok{0};
        uint32_t crc_errors{0};
        uint32_t bad_len{0};
        uint32_t timeouts{0};
        uint32_t dropped_bytes{0};
    };

    template<typename Callback>
    void feed(const uint8_t * data, size_t n, uint32_t now_ms, Callback && on_frame)
    {
        if (size_ > 0 && static_cast<uint32_t>(now_ms - last_byte_ms_) > kInterByteTimeoutMs)
        {
            size_ = 0;
            ++stats_.timeouts;
        }
        for(size_t i = 0; i < n; ++i){
            buf_[size_++] = data[i];
            last_byte_ms_ = now_ms;
            process(on_frame);
        }
    }

    const Stats & stats() const{return stats_;}
    void reset() {size_ = 0;}

private:
    void drop(size_t k)
    {
        std::memmove(buf_.data(), buf_.data() + k, size_ - k);
        size_ -= k;
    }

    template<typename Callback>
    void process(Callback & on_frame)
    {
        while (true){

            size_t skip = 0;
            while (skip < size_ && buf_[skip] != kStartByte){
                skip++;
            }
            if (skip > 0){
                drop(skip);
                stats_.dropped_bytes += static_cast<uint32_t>(skip);
            }
            if (size_ < kHeaderSize){
                return;
            }

            const size_t len = buf[6];
            if (len > kMaxPayload){
                drop(1);
                ++stats_.bad_len;
                continue;
            }

            const size_t total = kHeaderSize + len + kCrcSize;
            if (size_ < total){
                return;
            }

            const uint16_t calc = crc16_modbus(buf_.data(), kHeaderSize + len);
            const uint16_t got = read_u16_le(buf_.data() + kHeaderSize + len);

            if (calc != got){
                drop(1);
                ++stats._crc_errors;
                continue;
            }

            Frame f;
            f.type = static_cast<FrameType>(buf_[1]);
            f.seq = read_i32_le(buf_.data() + 2);
            f.len = static_cast<uint8_t>(len);
            std::memcpy(f.payload.data(), buf_.data() + kHeaderSize, len);
            drop(total);
            ++stats_.frame_ok;
            on_frame(f);

        }
    }

    std::array<uint8_t, kMaxFrameSize> buf_{};
    size_t size_{0};
    uint32_t last_byte_ms_{0};
    Stats stats_{};


}; // class FrameParser

struct CmdCyclic
{
    uint8_t control{0};
    uint8_t axis_enable{0};
    std::array<int32_t, kNumAxes> targets{};
};

struct StateCyclic
{
    uint32_t ack_seq{0};
    uint8_t state{0};
    uint8_t error{0};
    std::array<uint8_t, kNumAxes> axis_flags{0};
    std::array<uint8_t, kNumAxes> actual{0};
    std::array<uint16_t, kNumRange> range{};
    uint8_t queue_fill{0};
};

size_t pack(const CmdCyclic & m, uint8_t * out);
size_t pack(const StateCyclic & m, uint8_t * out);

bool unpack(const uint8_t * data, size_t len, CmdCyclic & m);
bool unpack(const uint8_t *data, size_t len, StateCyclic & m);

}// namespace protocol
} //namespace scara_hardware

#endif