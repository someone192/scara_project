#include "scara_hardware/protocol.hpp"

namespace scara_hardware
{
namespace protocol
{

uint16_t crc16_modbus(const uint16_t * data, size_t len)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++){
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit ++){
            if (crc & 1){
                crc = static_cast<uint16_t>((crc >> 1) ^ 0xA001);
            }else{
                crc = static_cast<uint16_t>(crc >> 1);
            }
        }
    }
    return crc;
}

size_t encode_frame(
    FrameType type, uint32_t seq, const uint8_t * payload, size_t len,
    uint8_t * out, size_t out_capacity)
{
    if (len > kMaxPayload){
        return 0;
    }

    const size_t total = kHeaderSize + len + kCrcSize;
    if (out_capacity < total){
        return 0;
    }
    out[0] = kStartByte;
    out[1] = static_cast<uint8_t>(type);
    write_u32_le(out + 2, seq);
    out[6] = static_cast<uint8_t>(len);
    if (len > 0){
        std::memcpy(out + kHeaderSize, payload, len);
    }
    write_u16_le(out + kHeaderSize + len, crc16_modbus(out, kHeaderSize + len));
    return total;

}

size_t pack(const CmdCyclic & m, uint8_t * out)
{
    out[0] = m.control;
    out[1] = m.axis_enable;
    for (size_t i = 0; i < kNumAxes; i++){
        write_i32_le(out + 2 + 4 * i, m.targets[i]);
    }
    return kCmdCyclicSize;
}

bool unpack(const uint8_t * data, size_t len, CmdCyclic & m)
{
    if (len != kCmdCyclicSize){
        return false;
    }
    m.control = data[0];
    m.axis_enable = data[1];
    for (size_t i = 0; i < kNumAxes; i++){
        m.targets[i] = read_i32_le(data + 2 + 4 * i);
    }
    return true;
}

size_t pack(const StateCyclic & m, uint8_t * out)
{
    write_u32_le(out + 0, m.ack_seq);
    out[4] = m.state;
    out[5] = m.error;
    for (size_t i = 0; i < kNumAxes; i++){
        out[6 + i] = m.axis_flags[i];
        write_u32_le(out + 10 + 4 * i, m.actual[i]);
    }
    for (size_t i = 0; i < kNumRange; i++){
        write_u16_le(out + 26 + 2 * i, m.range[i]);
    }
    out[26 + 2 * kNumRange] = m.queue_fill;
    return kStateCyclicSize;
}

bool unpack(const uint8_t * data, size_t len, StateCyclic & m)
{
    if (len != kStateCyclicSize){
        return false;
    }
    m.ack_seq = read_u32_le(data + 0);
    m.state = data[4];
    m.error = data[5];
    for (size_t i = 0; i < kNumAxes; i++){
        m.axis_flags[i] = data[i + 6];
        m.actual[i] = read_i32_le(data + 10 + 4 * i);
    }
    for (size_t i = 0; i < kNumRange; i++){
        m.range[i] = read_u16_le(data + 26 + 4 * i);
    }
    m.queue_fill = data[26 + 2 * kNumRange];
    return true;
}

} // protocol
} // scara_hardware