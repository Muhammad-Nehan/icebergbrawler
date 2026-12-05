#include "../Net/PacketSerializer.h"
#include <cassert>
#include <cstdio>

using namespace IceBrawlerNet;

int main()
{
	FClientInputPayload In{};
	In.MoveForward = 1.0f;
	In.MoveRight = -0.5f;
	In.ControlYawDeg = 135.25f;
	In.Buttons = BTN_Sprint | BTN_Jump;

	IceBrawlerDSA::TCustomDynamicArray<uint8_t> Bytes;
	assert(FPacketSerializer::SerializeStruct(EMessageType::UdpClientInput, 42, 7, 123456, In, Bytes));
	assert(Bytes.Size() == sizeof(FPacketHeader) + sizeof(FClientInputPayload));

	FPacketHeader Header{};
	FClientInputPayload Out{};
	assert(FPacketDeserializer::ExtractPayload(Bytes.RawData(), Bytes.Size(), Header, Out));
	assert(Header.PlayerId == 42);
	assert(Header.SequenceNumber == 7);
	assert(Header.TimestampMs == 123456);
	assert(Out.MoveForward == 1.0f);
	assert(Out.MoveRight == -0.5f);
	assert(Out.Buttons == (BTN_Sprint | BTN_Jump));

	// Corrupt magic check
	Bytes[0] = 0x00;
	assert(!FPacketDeserializer::ValidateHeader(Bytes.RawData(), Bytes.Size(), Header));

	// World snapshot stamina & exhausted state round-trip
	FWorldSnapshotPayload SnapIn{};
	SnapIn.ServerTick = 123;
	SnapIn.MatchPhase = static_cast<uint8_t>(EMatchPhase::Playing);
	SnapIn.PlayerCount = 1;
	SnapIn.Players[0].PlayerId = 42;
	SnapIn.Players[0].Health = 88;
	SnapIn.Players[0].Stamina = 14;
	SnapIn.Players[0].IsExhausted = 1;

	IceBrawlerDSA::TCustomDynamicArray<uint8_t> SnapBytes;
	assert(FPacketSerializer::SerializeStruct(EMessageType::UdpWorldSnapshot, 0, 99, 654321, SnapIn, SnapBytes));
	FPacketHeader SnapHdr{};
	FWorldSnapshotPayload SnapOut{};
	assert(FPacketDeserializer::ExtractPayload(SnapBytes.RawData(), SnapBytes.Size(), SnapHdr, SnapOut));
	assert(SnapOut.Players[0].Health == 88);
	assert(SnapOut.Players[0].Stamina == 14);
	assert(SnapOut.Players[0].IsExhausted == 1);

	std::printf("All Shared Net serialization tests PASSED!\n");
	return 0;
}
