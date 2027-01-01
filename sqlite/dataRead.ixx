module;
#include <Windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
export module dataread;
import sqlite;
import sqlitedefault;
import std;

using sqlite::Sql;
using std::wstring, std::vector;
using sqlitedefault::database_name, sqlitedefault::not_use_password;

namespace
{
	vector<wstring> split(const wstring& text)
	{
		std::wstringstream stream(text);
		vector<wstring> result;
		for (wstring word; stream >> word;)
			result.push_back(word);
		return result;
	}

	wstring join(const vector<wstring>& words)
	{
		wstring text;
		for (const auto& word : words)
			text += word + L"\n";
		return text;
	}

	// 旧格式使用同一张表保存索引、名单和抽取记录。
	bool validTitle(const wstring& name)
	{
		return !name.empty() && name != L"lists" && name != L"defaultList"
			&& !name.ends_with(L"last") && !name.ends_with(L"left")
			&& split(name) == vector<wstring>{name};
	}

	constexpr std::wstring_view prefix = L"\x02pbkdf2-sha256-600000:";
	wstring protect(const wstring& password, wstring salt = {})
	{
		if (salt.empty())
		{
			unsigned char bytes[16];
			if (BCryptGenRandom(nullptr, bytes, sizeof bytes, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
				throw std::runtime_error("Salt generation failed");
			for (auto b : bytes) salt += std::format(L"{:02x}", b);
		}
		unsigned char hash[32];
		BCRYPT_ALG_HANDLE algorithm{};
		if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
			throw std::runtime_error("SHA256 unavailable");
		auto rc = BCryptDeriveKeyPBKDF2(algorithm,
			(PUCHAR)password.data(), static_cast<ULONG>(password.size() * sizeof(wchar_t)),
			(PUCHAR)salt.data(), static_cast<ULONG>(salt.size() * sizeof(wchar_t)),
			600000, hash, sizeof hash, 0);
		BCryptCloseAlgorithmProvider(algorithm, 0);
		if (rc < 0) throw std::runtime_error("Password storage failed");
		wstring result = wstring(prefix) + salt;
		for (auto b : hash) result += std::format(L"{:02x}", b);
		return result;
	}

	bool matches(const wstring& stored, const wstring& password)
	{
		if (stored.empty() || stored == not_use_password || password.empty()) return false;
		if (!stored.starts_with(prefix)) return stored == password;
		return stored.size() == prefix.size() + 96
			&& protect(password, stored.substr(prefix.size(), 32)) == stored;
	}

	bool fontExists(const wstring& name)
	{
		if (name.empty() || name.size() >= LF_FACESIZE) return false;
		LOGFONTW lf{};
		lf.lfCharSet = DEFAULT_CHARSET;
		wcscpy_s(lf.lfFaceName, name.c_str());
		HDC dc = GetDC(nullptr);
		bool found = false;
		EnumFontFamiliesExW(dc, &lf, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) {
			*reinterpret_cast<bool*>(p) = true;
			return 0;
		}, reinterpret_cast<LPARAM>(&found), 0);
		ReleaseDC(nullptr, dc);
		return found;
	}
}

export namespace dataread
{
	class Data
	{
		std::mt19937 rng{ std::random_device{}() };
		vector<wstring> recent;
		wstring original;

		void startRound()
		{
			leftNames = defaultNames;
			std::shuffle(leftNames.begin(), leftNames.end(), rng);
			// 从末尾抽取。尽可能延后最近抽过的人，至少留一个候选。
			std::unordered_set<wstring> delayed;
			for (auto it = recent.rbegin(); it != recent.rend(); ++it)
			{
				if (!std::ranges::contains(defaultNames, *it)) continue;
				delayed.insert(*it);
				if (std::ranges::all_of(defaultNames, [&](const auto& n){ return delayed.contains(n); }))
				{
					delayed.erase(*it);
					break;
				}
			}
			std::stable_partition(leftNames.begin(), leftNames.end(),
				[&](const auto& n){ return delayed.contains(n); });
		}

		void load(Sql& sql, const wstring& title)
		{
			defaultList = title;
			original = title.empty() ? L"" : sql.get(title);
			defaultNames = split(original);
			recent = title.empty() ? vector<wstring>{} : split(sql.get(title + L"last"));
			if (recent.size() > 6) recent.erase(recent.begin(), recent.end() - 6);
			startRound();
		}

		void skin(Sql& sql)
		{
			auto get = [&](const wchar_t* key) { return sql.value(L"SELECT data FROM skin_table WHERE name=?", key); };
			if (get(L"theme") == L"default") return;
			auto font = get(L"font");
			if (fontExists(font)) fontName = font;
			ifTop = get(L"ifTop") != L"false";
			std::wstringstream in(get(L"color"));
			COLORREF colors[4];
			for (auto& color : colors)
			{
				int r, g, b;
				if (!(in >> r >> g >> b) || r < 0 || g < 0 || b < 0 || r > 255 || g > 255 || b > 255)
					return;
				color = RGB(r, g, b);
			}
			clientBC = colors[0];
			clientFC = colors[1];
			captionBC = colors[2];
			captionFC = colors[3];
		}

	public:
		COLORREF clientBC = RGB(255,255,255), clientFC = RGB(0,123,187);
		COLORREF captionBC = RGB(102,204,255), captionFC = RGB(255,255,255);
		wstring fontName = L"Simsun";
		bool ifTop = true;
		vector<wstring> lists, defaultNames, leftNames;
		wstring defaultList;

		void ini()
		{
			Sql sql{wstring(database_name)};
			sql.initialize(sqlitedefault::DB_INI);
			skin(sql);
			lists = split(sql.get(L"lists"));
			auto title = sql.get(L"defaultList");
			if (!std::ranges::contains(lists, title)) title.clear();
			load(sql, title);
		}

		void changeDefaultList(const wstring& title)
		{
			if (title == defaultList || !std::ranges::contains(lists, title)) return;
			Sql sql{wstring(database_name)};
			sql.run(L"BEGIN IMMEDIATE");
			if (!std::ranges::contains(split(sql.get(L"lists")), title))
				throw std::runtime_error("List has changed");
			sql.put(L"defaultList", title);
			sql.run(L"COMMIT");
			load(sql, title);
		}

		wstring nameRandom()
		{
			if (defaultNames.empty()) return L"名单为空";
			return defaultNames[std::uniform_int_distribution<size_t>(0, defaultNames.size() - 1)(rng)];
		}

		wstring nameOut()
		{
			if (defaultNames.empty()) return L"名单为空";
			if (leftNames.empty())
			{
				startRound();
				return L"抽完一轮";
			}
			auto name = leftNames.back();
			leftNames.pop_back();
			recent.push_back(name);
			if (recent.size() > 6) recent.erase(recent.begin());
			return name;
		}

		void saveHistory()
		{
			if (recent.empty() || defaultList.empty()) return;
			Sql sql{wstring(database_name)};
			sql.run(L"BEGIN IMMEDIATE");
			if (sql.get(defaultList) == original &&
				!std::ranges::contains(split(sql.get(L"lists")), defaultList + L"last"))
				sql.put(defaultList + L"last", join(recent));
			sql.run(L"COMMIT");
		}

		bool canCreate(const wstring& name) const
		{
			return validTitle(name) && !std::ranges::contains(lists, name);
		}

		bool createList(const wstring& name, const wstring& text, const wstring& password, bool select)
		{
			if (!canCreate(name) || split(text).empty()) return false;
			Sql sql{wstring(database_name)};
			auto stored = password.empty() ? wstring(not_use_password) : protect(password);
			sql.run(L"BEGIN IMMEDIATE");
			auto index = split(sql.get(L"lists"));
			if (std::ranges::contains(index, name) ||
				sql.run(L"SELECT 1 FROM list_table WHERE name IN (?,?,?)", {name, name + L"last", name + L"left"}))
				return false;
			index.push_back(name);
			sql.run(L"INSERT INTO list_table(name,data,password) VALUES(?,?,?)", {name,text,stored});
			sql.put(L"lists", join(index));
			if (select) sql.put(L"defaultList", name);
			sql.run(L"COMMIT");
			ini();
			return true;
		}

		// 无密码名单按界面约定只读，允许确认后删除。
		bool updateList(const wstring& text, const wstring& password, bool remove)
		{
			if (defaultList.empty() || (!remove && split(text).empty())) return false;
			Sql sql{wstring(database_name)};
			sql.run(L"BEGIN IMMEDIATE");
			auto index = split(sql.get(L"lists"));
			if (!std::ranges::contains(index, defaultList) || sql.get(defaultList) != original ||
				defaultList == L"lists" || defaultList == L"defaultList") return false;
			auto stored = sql.value(L"SELECT password FROM list_table WHERE name=?", defaultList);
			if (!(remove && stored == not_use_password) && !matches(stored, password)) return false;
			for (auto suffix : {L"last", L"left"})
				if (!std::ranges::contains(index, defaultList + suffix))
					sql.run(L"DELETE FROM list_table WHERE name=?", {defaultList + suffix});
			if (remove)
			{
				std::erase(index, defaultList);
				sql.run(L"DELETE FROM list_table WHERE name=?", {defaultList});
				sql.put(L"lists", join(index));
				if (sql.get(L"defaultList") == defaultList)
					sql.put(L"defaultList", index.empty() ? L"" : index.front());
			}
			else
			{
				if (!stored.starts_with(prefix)) stored = protect(password);
				sql.run(L"UPDATE list_table SET data=?,password=? WHERE name=?", {text,stored,defaultList});
			}
			sql.run(L"COMMIT");
			ini();
			return true;
		}
	};
	Data data;
}
