#include "StdAfx.h"

#ifdef ENABLE_SERVER_LOTTERY

#include "PythonNetworkStream.h"
#include "Packet.h"

#include <vector>

namespace
{
	enum
	{
		SERVER_LOTTERY_CLIENT_RANK_MAX = 10,
	};
}

bool CPythonNetworkStream::RecvServerLotteryPacket()
{
	TPacketGCServerLotteryHeader header;
	if (!Recv(sizeof(header), &header))
	{
		TraceError("RecvServerLotteryPacket: cannot read header");
		return false;
	}

	if (header.size < sizeof(TPacketGCServerLotteryHeader))
	{
		TraceError("RecvServerLotteryPacket: invalid packet size %u", header.size);
		Clear();
		return false;
	}

	switch (header.subheader)
	{
		case LOTTERY_SUBHEADER_GC_INFO:
		{
			if (header.size < sizeof(TPacketGCServerLotteryHeader) + sizeof(TPacketGCServerLotteryInfo))
			{
				TraceError("RecvServerLotteryPacket: info packet too small (%u)", header.size);
				Clear();
				return false;
			}

			TPacketGCServerLotteryInfo info;
			if (!Recv(sizeof(info), &info))
			{
				TraceError("RecvServerLotteryPacket: cannot read info");
				return false;
			}

			if (info.rankCount > SERVER_LOTTERY_CLIENT_RANK_MAX)
			{
				TraceError("RecvServerLotteryPacket: invalid rank count %u", info.rankCount);
				Clear();
				return false;
			}

			const WORD expectedSize = static_cast<WORD>(
				sizeof(TPacketGCServerLotteryHeader) +
				sizeof(TPacketGCServerLotteryInfo) +
				(info.rankCount * sizeof(TLotteryRankEntry)));

			if (header.size != expectedSize)
			{
				TraceError("RecvServerLotteryPacket: size mismatch got=%u expected=%u", header.size, expectedSize);
				Clear();
				return false;
			}

			PyObject* pyRankList = PyList_New(info.rankCount);
			if (!pyRankList)
				return false;

			for (BYTE i = 0; i < info.rankCount; ++i)
			{
				TLotteryRankEntry entry;
				if (!Recv(sizeof(entry), &entry))
				{
					Py_DECREF(pyRankList);
					TraceError("RecvServerLotteryPacket: cannot read rank entry %u", i);
					return false;
				}

				PyObject* pyEntry = Py_BuildValue("(isifi)",
					static_cast<int>(entry.level),
					entry.name,
					static_cast<int>(entry.amount),
					static_cast<double>(entry.percent),
					static_cast<int>(entry.slot));

				if (!pyEntry)
				{
					Py_DECREF(pyRankList);
					return false;
				}

				PyList_SET_ITEM(pyRankList, i, pyEntry);
			}

			PyObject* poArgs = PyTuple_New(15);
			if (!poArgs)
			{
				Py_DECREF(pyRankList);
				return false;
			}

			PyTuple_SET_ITEM(poArgs, 0, PyInt_FromLong(info.configId));
			PyTuple_SET_ITEM(poArgs, 1, PyString_FromString(info.lotteryName));
			PyTuple_SET_ITEM(poArgs, 2, PyInt_FromLong(info.itemDonateVnum));
			PyTuple_SET_ITEM(poArgs, 3, PyInt_FromLong(info.itemDonateCount));
			PyTuple_SET_ITEM(poArgs, 4, PyInt_FromLong(info.prizeVnum));
			PyTuple_SET_ITEM(poArgs, 5, PyInt_FromLong(info.prizeCount));
			PyTuple_SET_ITEM(poArgs, 6, PyInt_FromLong(info.totalPool));
			PyTuple_SET_ITEM(poArgs, 7, PyInt_FromLong(info.endTime));
			PyTuple_SET_ITEM(poArgs, 8, PyInt_FromLong(info.slot));
			PyTuple_SET_ITEM(poArgs, 9, PyInt_FromLong(info.poolPrizePercent));
			PyTuple_SET_ITEM(poArgs, 10, PyInt_FromLong(info.myLevel));
			PyTuple_SET_ITEM(poArgs, 11, PyString_FromString(info.myName));
			PyTuple_SET_ITEM(poArgs, 12, PyInt_FromLong(info.myAmount));
			PyTuple_SET_ITEM(poArgs, 13, PyFloat_FromDouble(info.myPercent));
			PyTuple_SET_ITEM(poArgs, 14, pyRankList);

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_ServerLotteryInfo", poArgs);
			return true;
		}

		case LOTTERY_SUBHEADER_GC_ERROR:
		{
			BYTE errorCode = 0;
			if (!Recv(sizeof(errorCode), &errorCode))
			{
				TraceError("RecvServerLotteryPacket: cannot read error code");
				return false;
			}

			const WORD remain = header.size - sizeof(TPacketGCServerLotteryHeader) - sizeof(BYTE);
			if (remain > 0)
			{
				std::vector<BYTE> dummy(remain);
				if (!Recv(remain, &dummy[0]))
					return false;
			}

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_ServerLotteryError", Py_BuildValue("(i)", errorCode));
			return true;
		}
	}

	TraceError("RecvServerLotteryPacket: unknown subheader %u", header.subheader);

	if (header.size > sizeof(TPacketGCServerLotteryHeader))
	{
		const WORD remain = header.size - sizeof(TPacketGCServerLotteryHeader);
		std::vector<BYTE> dummy(remain);
		if (!Recv(remain, &dummy[0]))
			return false;
	}

	return false;
}

void CPythonNetworkStream::SendServerLotteryOpen()
{
	TPacketCGServerLottery packet;
	packet.header = HEADER_CG_SERVER_LOTTERY;
	packet.subheader = LOTTERY_SUBHEADER_CG_OPEN;
	packet.count = 0;

	if (!Send(sizeof(packet), &packet))
		TraceError("SendServerLotteryOpen: send failed");
}

void CPythonNetworkStream::SendServerLotteryDonate(WORD count)
{
	TPacketCGServerLottery packet;
	packet.header = HEADER_CG_SERVER_LOTTERY;
	packet.subheader = LOTTERY_SUBHEADER_CG_DONATE;
	packet.count = count > 0 ? count : 1;

	if (!Send(sizeof(packet), &packet))
		TraceError("SendServerLotteryDonate: send failed");
}

#endif
