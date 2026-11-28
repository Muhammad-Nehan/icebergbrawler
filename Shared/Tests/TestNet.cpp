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

	std::printf("All Shared Net serialization tests PASSED!\n");
	return 0;
}
