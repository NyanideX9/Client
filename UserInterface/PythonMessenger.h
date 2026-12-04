#pragma once

class CPythonMessenger : public CSingleton<CPythonMessenger>
{
	public:
		typedef std::set<std::string> TFriendNameMap;
		typedef std::map<std::string, BYTE> TGuildMemberStateMap;
#ifdef MESSENGER_LAST_PLAYER_TIME
		typedef std::map<std::string, DWORD> TFriendLastPlayTimeMap;
#endif

		enum EMessengerGroupIndex
		{
			MESSENGER_GRUOP_INDEX_FRIEND,
			MESSENGER_GRUOP_INDEX_GUILD,
		};

	public:
		CPythonMessenger();
		virtual ~CPythonMessenger();

		void Destroy();

		// Friend
		void RemoveFriend(const char * c_szKey);
		void OnFriendLogin(const char * c_szKey);
#ifdef MESSENGER_LAST_PLAYER_TIME
		void OnFriendLogout(const char * c_szKey, DWORD dwLastPlayTime = 0);
#else
		void OnFriendLogout(const char * c_szKey);
#endif
		BOOL IsFriendByKey(const char * c_szKey);
		BOOL IsFriendByName(const char * c_szName);

		// Guild
		void AppendGuildMember(const char * c_szName);
		void RemoveGuildMember(const char * c_szName);
		void RemoveAllGuildMember();
		void LoginGuildMember(const char * c_szName);
		void LogoutGuildMember(const char * c_szName);
		void RefreshGuildMember();

		void SetMessengerHandler(PyObject* poHandler);

	protected:
		TFriendNameMap m_FriendNameMap;
		TGuildMemberStateMap m_GuildMemberStateMap;
#ifdef MESSENGER_LAST_PLAYER_TIME
		TFriendLastPlayTimeMap m_FriendLastPlayTimeMap;
#endif

	private:
		PyObject * m_poMessengerHandler;
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
