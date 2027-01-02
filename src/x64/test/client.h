// The test's client. It speaks the engine's protocol over UDP, as the game's
// client does, and plays by a script: it goes round the level's characters and
// things, points a weapon at each, fires and activates, dies and respawns, and
// in a single player game saves and loads.
//
// It runs in the server's process, in step with its frames. It uses the
// server's interface to find targets, which a real client would see.
#pragma once
#include <math.h>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "CheatDefs.h"
#include "MsgIDs.h"

typedef std::vector<BYTE> Bytes;

struct Writer
{
	Bytes b;
	Writer& Raw(const void* p, size_t n) { b.insert(b.end(), (const BYTE*)p, (const BYTE*)p + n); return *this; }
	Writer& Byte(int v)                  { b.push_back((BYTE)v); return *this; }
	Writer& Word(int v)                  { uint16 w = (uint16)v; return Raw(&w, 2); }
	Writer& Long(DWORD v)                { return Raw(&v, 4); }
	Writer& Float(float v)               { return Raw(&v, 4); }
	Writer& Vector(const LTVector& v)    { return Float(v.x).Float(v.y).Float(v.z); }
	Writer& String(const char* s)        { Word((int)strlen(s) + 1); return Raw(s, strlen(s) + 1); }
};

template <class T> static T Read(const BYTE* p) { T v; memcpy(&v, p, sizeof(v)); return v; }

// The connection, as src/engine/server/tcpdriver.cpp has it. The first byte
// of a packet is its id, with 0x80 if it is guaranteed; then its last four
// bytes are its number.
class Connection
{
public:
	bool m_bConnected, m_bBad;
	std::vector<Bytes> m_Messages;   // received, not yet read

	void Open(int port, const LTGUID& guid)
	{
		WSADATA data;
		WSAStartup(0x101, &data);
		m_Socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		u_long on = 1;
		ioctlsocket(m_Socket, FIONBIO, &on);
		int size = 16 << 20;
		setsockopt(m_Socket, SOL_SOCKET, SO_RCVBUF, (char*)&size, sizeof(size));
		memset(&m_Server, 0, sizeof(m_Server));
		m_Server.sin_family = AF_INET;
		m_Server.sin_port = htons((u_short)port);
		m_Server.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		m_bConnected = m_bBad = false;
		m_nSent = m_nNext = 0;
		SendRaw(Writer().Byte(0).Byte(3).Byte(0).Raw(&guid, sizeof(guid)).b);   // ask to join
	}

	void Close() { closesocket(m_Socket); }

	void Send(int id, const Writer& body = Writer(), bool guaranteed = true)
	{
		Writer w;
		w.Byte(id | (guaranteed ? 0x80 : 0)).Raw(body.b.data(), body.b.size());
		if (guaranteed) w.Long(m_nSent++);
		SendRaw(w.b);
	}

	void Receive()
	{
		static BYTE buffer[65536];
		int n;
		while ((n = recv(m_Socket, (char*)buffer, sizeof(buffer), 0)) > 0) OnPacket(Bytes(buffer, buffer + n));
		if (m_bConnected) SendRaw(Writer().Byte(0x41).Byte(0).Byte(0).Long(m_nNext - 1).Long(m_nSent).b);   // what has arrived
	}

private:
	SOCKET m_Socket;
	sockaddr_in m_Server;
	DWORD m_nSent, m_nNext;          // the number of the next packet to send, and to receive
	std::map<DWORD, Bytes> m_Early;  // arrived before the ones that they follow
	std::map<DWORD, std::map<int, Bytes> > m_Fragments;

	void SendRaw(const Bytes& b) { sendto(m_Socket, (const char*)b.data(), (int)b.size(), 0, (sockaddr*)&m_Server, sizeof(m_Server)); }

	void Bad(const char* what)
	{
		printf("FAILED: %s\n", what);
		m_bBad = true;
	}

	// Packets that are for the connection itself (id 1)
	void OnInternal(const Bytes& b)
	{
		const BYTE* p = b.data();
		switch (p[1])
		{
		case 0:   // an acknowledgement, which may ask for a ping's answer
			if (p[2]) SendRaw(Writer().Byte(0x41).Byte(2).Raw(p + 3, 2).b);
			break;
		case 1:
			Bad("the server closed the connection");
			m_bConnected = false;
			break;
		case 2:   // a ping's answer
			break;
		case 3:   // several packets, each after its length
			for (size_t i = 2; i + 2 <= b.size();)
			{
				size_t size = Read<uint16>(p + i);
				i += 2;
				if (i + size > b.size()) { Bad("a bad group of packets"); return; }
				OnPacket(Bytes(p + i, p + i + size));
				i += size;
			}
			break;
		case 4:   // one of a packet's four parts
		{
			DWORD number = Read<DWORD>(p + 3);
			std::map<int, Bytes>& parts = m_Fragments[number];
			parts[p[2] & 15] = Bytes(b.begin() + 7, b.end());
			if (parts.size() < 4) return;
			Writer whole;
			for (auto& part : parts) whole.Raw(part.second.data(), part.second.size());
			whole.Long(number);
			m_Fragments.erase(number);
			OnPacket(whole.b);
			break;
		}
		default:
			Bad("an unknown kind of packet");
		}
	}

	void OnPacket(const Bytes& b)
	{
		if (b.size() < 2) return;
		if (b[0] == 0)   // about joining
		{
			if (b[1] == 5) m_bConnected = true;
			else Bad("the server refused the connection");
			return;
		}
		if ((b[0] & 0x3f) == 1) { OnInternal(b); return; }
		if (!(b[0] & 0x80)) { Deliver(b.data(), b.size()); return; }
		DWORD number = Read<DWORD>(b.data() + b.size() - 4);
		if (number < m_nNext) return;   // a second copy
		m_Early[number] = b;
		for (auto it = m_Early.find(m_nNext); it != m_Early.end(); it = m_Early.find(m_nNext))
		{
			Bytes next = it->second;
			m_Early.erase(it);
			m_nNext++;
			Deliver(next.data(), next.size() - 4);
		}
	}

	void Deliver(const BYTE* p, size_t n)
	{
		if ((p[0] & 0x3f) != 14)
		{
			m_Messages.push_back(Bytes(p, p + n));
			m_Messages.back()[0] &= 0x3f;
			return;
		}
		for (size_t i = 1; i < n && p[i];)   // several messages, each after its length
		{
			size_t size = p[i++];
			if (i + size > n) { Bad("a bad group of messages"); return; }
			m_Messages.push_back(Bytes(p + i, p + i + size));
			i += size;
		}
	}
};

// The engine's messages: from the server (STC), and to it (CTS)
enum
{
	STC_UNLOADWORLD = 5, STC_LOADWORLD = 6, STC_MESSAGE = 13, STC_PRELOAD = 0x15, STC_FILES = 0x32,
	CTS_HELLO = 5, CTS_GOODBYE = 6, CTS_COMMANDS = 7, CTS_LOADED = 9, CTS_MESSAGE = 11, CTS_FILES = 0x36
};

struct Weapon { int weapon, ammo, type; };

class Player
{
public:
	void Join(int port, int id, const LTGUID& guid, bool multiplayer, const char* world, int frames)
	{
		m_nID = id;
		m_bMultiplayer = multiplayer;
		m_sWorld = world;
		m_nFrames = frames;
		m_nFrame = m_nPlayed = m_nMessages = 0;
		m_nInWorld = -1;
		m_bHello = false;
		m_nMoveCode = 0;
		m_vPos.Init();
		m_vAim.Init(0, 0, 1);
		sprintf(m_sName, "Player%d", id);
		ReadWeapons();
		m_Net.Open(port, guid);
	}

	void Update()
	{
		m_Net.Receive();
		for (size_t i = 0; i < m_Net.m_Messages.size(); i++) OnMessage(m_Net.m_Messages[i]);
		m_Net.m_Messages.clear();
		if (m_Net.m_bConnected) Play();
		m_nFrame++;
	}

	// Returns whether all went as it should.
	bool Leave()
	{
		int expected = m_bMultiplayer ? 1 : 2;   // the start, and the load
		printf("%s: %d messages, %d weapons, entered the level %d time(s) of %d\n", m_sName, m_nMessages, (int)m_Weapons.size(), m_nPlayed, expected);
		m_Net.Send(CTS_GOODBYE);
		m_Net.Close();
		return m_nPlayed == expected && !m_Weapons.empty() && !m_Net.m_bBad;
	}

private:
	Connection m_Net;
	int m_nID, m_nFrames, m_nFrame;
	bool m_bMultiplayer, m_bHello;
	char m_sName[16];
	std::string m_sWorld;
	int m_nPlayed, m_nMessages;
	int m_nInWorld;                  // frames since the player got into the level, or -1
	BYTE m_nMoveCode;                // the server's last move of the player, to be sent back
	LTVector m_vPos, m_vAim;
	std::vector<HOBJECT> m_Targets;
	std::vector<Weapon> m_Weapons;

	void Send(int messageID, Writer body = Writer(), bool guaranteed = true)
	{
		m_Net.Send(CTS_MESSAGE, body.Byte(messageID), guaranteed);
	}

	// ---- what the server says ----

	void OnMessage(const Bytes& b)
	{
		const BYTE* p = b.data();
		m_nMessages++;
		switch (p[0])
		{
		case STC_UNLOADWORLD: m_nInWorld = -1; break;
		case STC_LOADWORLD:   m_Net.Send(CTS_LOADED, Writer().Byte(0)); break;
		case STC_PRELOAD:     if (p[1] == 1) m_Net.Send(CTS_LOADED, Writer().Byte(1)); break;
		case STC_MESSAGE:     OnGameMessage(p, b.back()); break;
		case STC_FILES:       // the level's files: an id, a size and a name each. Say that we have them.
		{
			Writer have;
			for (size_t i = 1; i < b.size(); i += 7 + strlen((const char*)p + i + 6)) have.Word(Read<uint16>(p + i) | 0x8000);
			m_Net.Send(CTS_FILES, have);
			break;
		}
		}
	}

	void OnGameMessage(const BYTE* p, int messageID)
	{
		switch (messageID)
		{
		case MID_PLAYER_MULTIPLAYER_INIT:
			Send(MID_PLAYER_MULTIPLAYER_INIT, Writer().String(m_sName).String("Hero,action").String("").String(""));
			// and then as in a single player game
		case MID_PLAYER_SINGLEPLAYER_INIT:
			m_nPlayed++;
			m_nInWorld = 0;
			printf("%s: in the level, frame %d\n", m_sName, m_nFrame);
			break;
		case MID_SERVERFORCEPOS:
			m_nMoveCode = p[1];
			memcpy(&m_vPos, p + 2, sizeof(m_vPos));
			break;
		case MID_PLAYER_INFOCHANGE:
			// A respawn and some levels' scripts take all weapons away. The game's
			// client then chooses one. Without one, a save is made that cannot be
			// loaded: the server crashes, as retail does (CAttachmentWeapon::Load).
			if (p[1] == IC_RESET_INVENTORY_ID) Arm();
			break;
		case MID_SERVER_ERROR:
			printf("FAILED: %s: server error %d\n", m_sName, p[1]);
			m_Net.m_bBad = true;
			break;
		case MID_HANDSHAKE:
			if (p[1] == 0) Send(MID_HANDSHAKE, Writer().Byte(0).Word(Read<uint16>(p + 2)).Long(0));
			if (p[1] == 1)
			{
				DWORD mask = Read<DWORD>(p + 2);
				Send(MID_HANDSHAKE, Writer().Byte(2).Long(mask ^ Read<DWORD>((BYTE*)m_sName))
				     .Long(FileCRC("Attributes\\Weapons.txt") ^ mask).Long(FileCRC("cshell.dll") ^ mask));
			}
			break;
		}
	}

	// ---- what the player does ----

	void Play()
	{
		if (!m_bHello)
		{
			BYTE client[20] = {};   // the game's NetClientData: a name and a team
			strcpy((char*)client, m_sName);
			client[16] = 255;
			m_Net.Send(CTS_HELLO, Writer().Word(sizeof(client)).Raw(client, sizeof(client)));
			m_bHello = true;
		}
		if (m_nInWorld < 0) return;
		int frame = m_nInWorld++;
		if (frame == 0) { EnterLevel(); return; }
		if (frame == 5) FindTargets();
		if (!m_bMultiplayer && m_nPlayed == 1)
		{
			if (m_nFrame == m_nFrames / 3) SaveGame("Save/test.sav");
			if (m_nFrame == m_nFrames * 2 / 3) { LoadGame("Save/test.sav"); m_nInWorld = -1; return; }
		}
		if (frame >= 10 && !m_Targets.empty()) Fight((frame - 10) / 24, (frame - 10) % 24);
		if (m_bMultiplayer && frame == 60 + m_nID) Send(MID_PLAYER_MESSAGE, Writer().Raw("hello", 6));
		if (m_bMultiplayer && frame == 150 + 20 * m_nID) Send(MID_FRAG_SELF);
		if (frame % 40 == 39) Send(MID_PLAYER_RESPAWN);
		// where the player is, and looks (CMoveMgr and CGameServerShell::HandlePlayerUpdate)
		Send(MID_PLAYER_UPDATE, Writer().Word(1).Byte((int)(atan2(m_vAim.x, m_vAim.z) * (127 / 3.14159265))).Byte(0)
		     .Byte(m_nMoveCode).Vector(m_vPos).Vector(LTVector(0, 0, 0)).Byte(1).Byte(0).Long(0xffffffff), false);
		if (frame % 10 == 0) m_Net.Send(CTS_COMMANDS, Writer().Byte(30).Byte(0), false);   // 30 updates a second; no keys
	}

	void EnterLevel()
	{
		m_Targets.clear();
		Send(MID_PLAYER_INITVARS, Writer().Byte(1));
		if (!m_bMultiplayer)
		{
			Send(MID_DIFFICULTY, Writer().Byte(1));
			Send(MID_SINGLEPLAYER_START);
			Send(MID_PLAYER_CHEAT, Writer().Byte(CHEAT_GOD).Byte(0));
			Arm();
		}
		Send(MID_PLAYER_UPDATE, Writer().Word(16).Byte(1));
	}

	void Arm()
	{
		if (m_bMultiplayer || m_Weapons.empty()) return;   // it allows no cheats
		Send(MID_PLAYER_CHEAT, Writer().Byte(CHEAT_FULL_WEAPONS).Byte(0));
		Send(MID_PLAYER_CHEAT, Writer().Byte(CHEAT_MODSQUAD).Byte(0));
		Send(MID_PLAYER_CHEAT, Writer().Byte(CHEAT_FULL_GEAR).Byte(0));
		Send(MID_WEAPON_CHANGE, Writer().Byte(m_Weapons[0].weapon));
	}

	void Fight(int turn, int step)
	{
		HOBJECT hTarget = m_Targets[(turn + m_nID * 3) % m_Targets.size()];
		if (!Exists(hTarget) || m_Weapons.empty()) return;
		const Weapon& w = m_Weapons[turn % m_Weapons.size()];
		LTVector target;
		g_pLTServer->GetObjectPos(hTarget, &target);
		if (step == 0)
		{
			if (!m_bMultiplayer) m_vPos = PlaceNear(target, turn);   // in a multiplayer game the server would object
			Send(MID_WEAPON_CHANGE, Writer().Byte(w.weapon));
			Send(MID_PLAYER_CLIENTMSG, Writer().Byte(CP_WEAPON_STATUS).Byte(2));
		}
		LTVector d = target - m_vPos;
		float length = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
		if (length > 1) m_vAim = d * (1 / length);
		if (step == 3) Send(MID_PLAYER_ACTIVATE, Writer().Vector(m_vPos).Vector(m_vAim).Byte(0));
		if (step >= 5 && step % 3 == 0)
			Send(MID_WEAPON_FIRE, Writer().Vector(m_vPos).Vector(m_vPos).Vector(m_vAim).Byte(turn * 7 + step).Byte(w.weapon)
			     .Byte(w.ammo).Byte(w.type).Byte(0).Byte(20).Long(m_nFrame * 50).Word(ObjectID(hTarget)), false);
	}

	static void AddSettings(Writer& w)   // the game's own data in a save: any will do
	{
		w.Word(40);
		for (int i = 0; i < 40; i++) w.Byte(i);
	}

	void SaveGame(const char* file)
	{
		printf("%s: saves, frame %d\n", m_sName, m_nFrame);
		Writer w;
		w.Byte(0).String(file).Float(-1).Long(0);
		AddSettings(w);
		Send(MID_SAVE_GAME, w);
	}

	void LoadGame(const char* file)
	{
		printf("%s: loads, frame %d\n", m_sName, m_nFrame);
		Writer w;
		w.Byte(3).Byte(1).Byte(1);   // LOAD_RESTORE_GAME (ClientServerShared.h)
		w.String(m_sWorld.c_str()).String(" ").String(file).Float(-1).Long(0);
		AddSettings(w);
		Send(MID_LOAD_GAME, w);
	}

	// ---- what the player knows ----

	template <class F> static void EachObject(F f)
	{
		HOBJECT h;
		for (h = g_pLTServer->GetNextObject(0); h; h = g_pLTServer->GetNextObject(h)) f(h);
		for (h = g_pLTServer->GetNextInactiveObject(0); h; h = g_pLTServer->GetNextInactiveObject(h)) f(h);
	}

	static bool Exists(HOBJECT hObject)
	{
		bool found = false;
		EachObject([&](HOBJECT h) { found |= h == hObject; });
		return found;
	}

	// The level's characters and some of its things, by turns
	void FindTargets()
	{
		std::vector<HOBJECT> characters, things;
		const char* kinds[] = { "CAI", "CPlayerObj", "Door", "Switch", "PickupItem", "Breakable", "Prop" };
		for (int i = 0; i < 7; i++)
		{
			HCLASS hClass = g_pLTServer->GetClass((char*)kinds[i]);
			size_t most = things.size() + 6;
			if (!hClass || (i == 1 && !m_bMultiplayer)) continue;
			EachObject([&](HOBJECT h)
			{
				if (!g_pLTServer->IsKindOf(g_pLTServer->GetObjectClass(h), hClass)) return;
				if (i < 2) characters.push_back(h);
				else if (things.size() < most) things.push_back(h);
			});
		}
		for (size_t i = 0; i < characters.size() || i < things.size(); i++)
		{
			if (i < characters.size()) m_Targets.push_back(characters[i]);
			if (i < things.size()) m_Targets.push_back(things[i]);
		}
	}

	// A place with a clear view of the target, or one above it
	static LTVector PlaceNear(const LTVector& target, int turn)
	{
		for (int i = 0; i < 8; i++)
		{
			float angle = ((i + turn) & 7) * (3.14159265f / 4);
			LTVector place = target;
			place.x += cosf(angle) * 120;
			place.z += sinf(angle) * 120;
			IntersectQuery query;
			IntersectInfo info;
			query.m_From = target;
			query.m_To = place;
			query.m_Flags = 0;
			if (!g_pLTServer->IntersectSegment(&query, &info)) return place;
		}
		LTVector above = target;
		above.y += 40;
		return above;
	}

	static int ObjectID(HOBJECT hObject)   // as messages have it
	{
		uint16 id = 0xffff;
		HMESSAGEWRITE hMessage = g_pLTServer->StartHMessageWrite();
		g_pLTServer->WriteToMessageObject(hMessage, hObject);
		hMessage->ResetPos();
		hMessage->ReadWordFL(id);
		g_pLTServer->EndHMessageWrite(hMessage);
		return id;
	}

	static std::string ReadFile(const char* name)
	{
		ILTStream* pStream = 0;
		if (g_pLTServer->OpenFile((char*)name, &pStream) != LT_OK || !pStream) return "";
		std::string s(pStream->GetLen(), 0);
		if (!s.empty()) pStream->Read(&s[0], (uint32)s.size());
		pStream->Release();
		return s;
	}

	static DWORD FileCRC(const char* name)   // as the game works it out
	{
		DWORD crc = 0xffffffff;
		for (char c : ReadFile(name))
		{
			crc ^= (BYTE)c;
			for (int i = 0; i < 8; i++) crc = crc & 1 ? crc >> 1 ^ 0xEDB88320 : crc >> 1;
		}
		return ~crc;
	}

	// Each weapon with each of its kinds of ammunition, from the game's Weapons.txt
	void ReadWeapons()
	{
		std::string text = ReadFile("Attributes\\Weapons.txt");
		std::map<std::string, Weapon> ammo;
		std::vector<std::pair<int, std::string> > uses;
		std::string ammoName;
		int weapon = -1, number = -1;
		for (size_t i = 0, end; i < text.size(); i = end + 1)
		{
			end = text.find('\n', i);
			if (end == std::string::npos) end = text.size();
			std::string line = text.substr(i, end - i);
			char key[64], value[128];
			int n;
			if (line[0] == '[')
			{
				weapon = sscanf(line.c_str(), "[Weapon%d]", &n) == 1 ? n : -1;
				number = sscanf(line.c_str(), "[Ammo%d]", &n) == 1 ? n : -1;
			}
			else if (sscanf(line.c_str(), " %63[A-Za-z0-9_] = \"%127[^\"]\"", key, value) == 2)
			{
				if (number >= 0 && !strcmp(key, "Name")) { ammoName = value; ammo[ammoName].ammo = number; }
				if (weapon >= 0 && !strncmp(key, "AmmoName", 8)) uses.push_back(std::make_pair(weapon, std::string(value)));
			}
			else if (number >= 0 && sscanf(line.c_str(), " Type = %d", &n) == 1) ammo[ammoName].type = n;
		}
		m_Weapons.clear();
		for (auto& use : uses)
			if (ammo.count(use.second))
			{
				Weapon w = ammo[use.second];
				w.weapon = use.first;
				m_Weapons.push_back(w);
			}
	}
};
