module;
#include <sqlite3.h>
export module sqlite;
import std;

export namespace sqlite
{
	// 单连接、单语句。未提交的事务在连接关闭时自动回滚。
	class Sql
	{
		sqlite3* db = nullptr;
		sqlite3_stmt* stmt = nullptr;

		void check(int rc) const
		{
			if (rc != SQLITE_OK)
				throw std::runtime_error(sqlite3_errmsg(db));
		}

	public:
		explicit Sql(const std::wstring& path)
		{
			if (sqlite3_open16(path.c_str(), &db) != SQLITE_OK)
			{
				sqlite3_close(db);
				throw std::runtime_error("Cannot open database");
			}
			sqlite3_busy_timeout(db, 1500);
		}
		Sql(const Sql&) = delete;
		Sql& operator=(const Sql&) = delete;
		~Sql()
		{
			sqlite3_finalize(stmt);
			sqlite3_close(db);
		}

		bool run(const wchar_t* query, std::initializer_list<std::wstring_view> args = {})
		{
			sqlite3_finalize(stmt);
			stmt = nullptr;
			check(sqlite3_prepare16_v2(db, query, -1, &stmt, nullptr));
			int i = 0;
			for (auto value : args)
				check(sqlite3_bind_text16(stmt, ++i, value.empty() ? L"" : value.data(),
					static_cast<int>(value.size() * sizeof(wchar_t)), SQLITE_TRANSIENT));
			int rc = sqlite3_step(stmt);
			if (rc == SQLITE_ROW)
				return true;
			if (rc != SQLITE_DONE)
				check(rc);
			return false;
		}

		void initialize(std::wstring_view script)
		{
			while (!script.empty())
			{
				auto pos = script.find(L';');
				run(std::wstring(script.substr(0, pos)).c_str());
				if (pos == script.npos) break;
				script.remove_prefix(pos + 1);
			}
		}

		std::wstring value(const wchar_t* query, std::wstring_view key)
		{
			if (!run(query, {key})) return {};
			auto p = static_cast<const wchar_t*>(sqlite3_column_text16(stmt, 0));
			return p ? p : L"";
		}

		std::wstring get(std::wstring_view key)
		{
			return value(L"SELECT data FROM list_table WHERE name=?", key);
		}
		void put(std::wstring_view key, std::wstring_view text)
		{
			run(L"INSERT OR REPLACE INTO list_table(name,data) VALUES(?,?)", {key, text});
		}
	};
}
