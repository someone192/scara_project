#include <gtest/gtest.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "scara_hardware/protocol.hpp"

using namespace scara_hardware::protocol;  // NOLINT

namespace
{
std::vector<uint8_t> hex(const std::string & s)
{
  std::vector<uint8_t> out;
  std::istringstream is(s);
  std::string tok;
  while (is >> tok) {
    out.push_back(static_cast<uint8_t>(std::stoul(tok, nullptr, 16)));
  }
  return out;
}

// Векторы из docs/protocol.md, раздел 10 (посчитаны независимой реализацией на Python).
const char * kV1 =
  "AA 00 01 00 00 00 12 01 03 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 A2 70";
const char * kV2 =
  "AA 00 02 00 00 00 12 01 03 E8 03 00 00 18 FC FF FF 00 00 00 00 00 00 00 00 97 AE";
const char * kV3 = "AA 05 00 00 00 00 01 01 5F 5C";
const char * kV4 =
  "AA 01 07 00 00 00 23 02 00 00 00 02 00 01 01 00 00 E8 03 00 00 18 FC FF FF 00 00 00 00 "
  "00 00 00 00 FF FF FF FF FF FF FF FF 00 E2 07";
const char * kV5 =
  "AA 00 01 00 00 00 12 01 03 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 FF A2 70";

// Скармливает байты парсеру и собирает принятые кадры.
std::vector<Frame> feed_all(
  FrameParser & p, const std::vector<uint8_t> & bytes, uint32_t now_ms = 0)
{
  std::vector<Frame> frames;
  p.feed(bytes.data(), bytes.size(), now_ms, [&](const Frame & f) {frames.push_back(f);});
  return frames;
}
}  // namespace

// ------------------------------------------------------------------------ CRC
TEST(Crc, CheckValue)
{
  const std::string s = "123456789";
  EXPECT_EQ(crc16_modbus(reinterpret_cast<const uint8_t *>(s.data()), s.size()), 0x4B37);
}

// ---------------------------------------------------------------- кодирование
TEST(Encode, V1CmdCyclic)
{
  CmdCyclic m;
  m.control = kControlEnable;
  m.axis_enable = 0x03;
  uint8_t payload[kMaxPayload];
  const size_t n = pack(m, payload);
  ASSERT_EQ(n, kCmdCyclicSize);
  uint8_t out[kMaxFrameSize];
  const size_t total = encode_frame(FrameType::CmdCyclic, 1, payload, n, out, sizeof(out));
  EXPECT_EQ(std::vector<uint8_t>(out, out + total), hex(kV1));
}

TEST(Encode, V2NegativeTarget)
{
  CmdCyclic m;
  m.control = kControlEnable;
  m.axis_enable = 0x03;
  m.targets = {1000, -1000, 0, 0};
  uint8_t payload[kMaxPayload];
  const size_t n = pack(m, payload);
  uint8_t out[kMaxFrameSize];
  const size_t total = encode_frame(FrameType::CmdCyclic, 2, payload, n, out, sizeof(out));
  EXPECT_EQ(std::vector<uint8_t>(out, out + total), hex(kV2));
}

TEST(Encode, V3Hello)
{
  const uint8_t payload[] = {1};
  uint8_t out[kMaxFrameSize];
  const size_t total = encode_frame(FrameType::Hello, 0, payload, 1, out, sizeof(out));
  EXPECT_EQ(std::vector<uint8_t>(out, out + total), hex(kV3));
}

TEST(Encode, V4StateCyclic)
{
  StateCyclic m;
  m.ack_seq = 2;
  m.state = static_cast<uint8_t>(State::Ready);
  m.axis_flags = {kAxisHomed, kAxisHomed, 0, 0};
  m.actual = {1000, -1000, 0, 0};
  m.range = {kRangeNoData, kRangeNoData, kRangeNoData, kRangeNoData};
  uint8_t payload[kMaxPayload];
  const size_t n = pack(m, payload);
  ASSERT_EQ(n, kStateCyclicSize);
  uint8_t out[kMaxFrameSize];
  const size_t total = encode_frame(FrameType::StateCyclic, 7, payload, n, out, sizeof(out));
  EXPECT_EQ(std::vector<uint8_t>(out, out + total), hex(kV4));
}

TEST(Encode, RejectsTooLongPayload)
{
  uint8_t payload[kMaxPayload + 1] = {};
  uint8_t out[kMaxFrameSize + 1];
  EXPECT_EQ(encode_frame(FrameType::Ack, 0, payload, kMaxPayload + 1, out, sizeof(out)), 0u);
}

TEST(Encode, RejectsSmallOutputBuffer)
{
  const uint8_t payload[] = {1};
  uint8_t out[5];
  EXPECT_EQ(encode_frame(FrameType::Hello, 0, payload, 1, out, sizeof(out)), 0u);
}

// ----------------------------------------------------------------- сообщения
TEST(Messages, CmdCyclicRoundTrip)
{
  CmdCyclic a;
  a.control = kControlEnable | kControlSafeStop;
  a.axis_enable = 0x0F;
  a.targets = {-2147483647 - 1, -1, 123456, 2147483647};
  uint8_t buf[kCmdCyclicSize];
  pack(a, buf);
  CmdCyclic b;
  ASSERT_TRUE(unpack(buf, sizeof(buf), b));
  EXPECT_EQ(b.control, a.control);
  EXPECT_EQ(b.axis_enable, a.axis_enable);
  EXPECT_EQ(b.targets, a.targets);
}

TEST(Messages, StateCyclicRoundTrip)
{
  StateCyclic a;
  a.ack_seq = 0xDEADBEEF;
  a.state = 3;
  a.error = 5;
  a.axis_flags = {1, 2, 4, 8};
  a.actual = {-5, 5, 100000, -100000};
  a.range = {0, 1234, 65534, kRangeNoData};
  a.queue_fill = 7;
  uint8_t buf[kStateCyclicSize];
  pack(a, buf);
  StateCyclic b;
  ASSERT_TRUE(unpack(buf, sizeof(buf), b));
  EXPECT_EQ(b.ack_seq, a.ack_seq);
  EXPECT_EQ(b.state, a.state);
  EXPECT_EQ(b.error, a.error);
  EXPECT_EQ(b.axis_flags, a.axis_flags);
  EXPECT_EQ(b.actual, a.actual);
  EXPECT_EQ(b.range, a.range);
  EXPECT_EQ(b.queue_fill, a.queue_fill);
}

TEST(Messages, UnpackRejectsWrongLength)
{
  uint8_t buf[kStateCyclicSize] = {};
  CmdCyclic c;
  StateCyclic s;
  EXPECT_FALSE(unpack(buf, kCmdCyclicSize - 1, c));
  EXPECT_FALSE(unpack(buf, kStateCyclicSize + 1, s));
}

// -------------------------------------------------------------------- парсер
TEST(Parser, WholeFrame)
{
  FrameParser p;
  auto frames = feed_all(p, hex(kV2));
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_EQ(frames[0].type, FrameType::CmdCyclic);
  EXPECT_EQ(frames[0].seq, 2u);
  EXPECT_EQ(frames[0].len, kCmdCyclicSize);
  CmdCyclic m;
  ASSERT_TRUE(unpack(frames[0].payload.data(), frames[0].len, m));
  EXPECT_EQ(m.targets[1], -1000);
}

TEST(Parser, ByteByByte)
{
  FrameParser p;
  std::vector<Frame> frames;
  for (uint8_t b : hex(kV4)) {
    p.feed(&b, 1, 0, [&](const Frame & f) {frames.push_back(f);});
  }
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_EQ(frames[0].type, FrameType::StateCyclic);
  EXPECT_EQ(frames[0].seq, 7u);
}

TEST(Parser, TwoChunks)
{
  const auto v = hex(kV1);
  FrameParser p;
  std::vector<Frame> frames;
  auto cb = [&](const Frame & f) {frames.push_back(f);};
  p.feed(v.data(), 10, 0, cb);
  EXPECT_TRUE(frames.empty());
  p.feed(v.data() + 10, v.size() - 10, 1, cb);
  ASSERT_EQ(frames.size(), 1u);
}

TEST(Parser, TwoFramesInOneChunk)
{
  auto bytes = hex(kV1);
  const auto v2 = hex(kV2);
  bytes.insert(bytes.end(), v2.begin(), v2.end());
  FrameParser p;
  auto frames = feed_all(p, bytes);
  ASSERT_EQ(frames.size(), 2u);
  EXPECT_EQ(frames[0].seq, 1u);
  EXPECT_EQ(frames[1].seq, 2u);
}

TEST(Parser, GarbageBeforeFrame)
{
  auto bytes = std::vector<uint8_t>{0x00, 0x13, 0x37, 0xFF};
  const auto v = hex(kV1);
  bytes.insert(bytes.end(), v.begin(), v.end());
  FrameParser p;
  auto frames = feed_all(p, bytes);
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_EQ(p.stats().dropped_bytes, 4u);
}

TEST(Parser, FalseStartByteBeforeRealFrame)
{
  // Ложная метка 0xAA перед настоящим кадром: настоящий кадр не должен потеряться.
  auto bytes = std::vector<uint8_t>{0xAA, 0x01, 0x02};
  const auto v = hex(kV1);
  bytes.insert(bytes.end(), v.begin(), v.end());
  FrameParser p;
  auto frames = feed_all(p, bytes);
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_EQ(frames[0].seq, 1u);
}

TEST(Parser, BadCrcThenGoodFrame)
{
  auto bytes = hex(kV5);
  const auto v = hex(kV2);
  bytes.insert(bytes.end(), v.begin(), v.end());
  FrameParser p;
  auto frames = feed_all(p, bytes);
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_EQ(frames[0].seq, 2u);
  EXPECT_GE(p.stats().crc_errors, 1u);
}

TEST(Parser, BadFrameAloneIsRejected)
{
  FrameParser p;
  auto frames = feed_all(p, hex(kV5));
  EXPECT_TRUE(frames.empty());
  EXPECT_GE(p.stats().crc_errors, 1u);
}

TEST(Parser, TooLongLenIsRejectedWithoutWaiting)
{
  // len = 0xFF > kMaxPayload: парсер не должен ждать 255 байт.
  auto bytes = std::vector<uint8_t>{0xAA, 0x00, 0x01, 0x00, 0x00, 0x00, 0xFF};
  const auto v = hex(kV1);
  bytes.insert(bytes.end(), v.begin(), v.end());
  FrameParser p;
  auto frames = feed_all(p, bytes);
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_EQ(p.stats().bad_len, 1u);
}

TEST(Parser, TruncatedFrameTimesOut)
{
  const auto v = hex(kV1);
  FrameParser p;
  std::vector<Frame> frames;
  auto cb = [&](const Frame & f) {frames.push_back(f);};
  p.feed(v.data(), 10, 0, cb);           // обрыв: пришло только 10 байт
  p.feed(nullptr, 0, 20, cb);            // прошло 20 мс > 15 мс
  EXPECT_EQ(p.stats().timeouts, 1u);
  p.feed(v.data(), v.size(), 21, cb);    // следующий кадр целиком принимается
  ASSERT_EQ(frames.size(), 1u);
}

TEST(Parser, NoTimeoutWithinLimit)
{
  const auto v = hex(kV1);
  FrameParser p;
  std::vector<Frame> frames;
  auto cb = [&](const Frame & f) {frames.push_back(f);};
  p.feed(v.data(), 10, 0, cb);
  p.feed(v.data() + 10, v.size() - 10, 15, cb);   // ровно 15 мс: ещё не тайм-аут
  EXPECT_EQ(frames.size(), 1u);
  EXPECT_EQ(p.stats().timeouts, 0u);
}

// ---------------------------------------------------------------------- seq
TEST(Seq, NewerAndWraparound)
{
  EXPECT_TRUE(seq_is_newer(2, 1));
  EXPECT_FALSE(seq_is_newer(1, 2));
  EXPECT_FALSE(seq_is_newer(5, 5));
  EXPECT_TRUE(seq_is_newer(0, 0xFFFFFFFFu));    // переполнение счётчика
  EXPECT_FALSE(seq_is_newer(0xFFFFFFFFu, 0));
}
