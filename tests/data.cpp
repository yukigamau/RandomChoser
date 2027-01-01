import std;
import dataread;
import sqlite;

void check(bool result, int line)
{
	if (!result) throw std::runtime_error(std::format("Failed at line {}", line));
}
#define CHECK(expr) check((expr), __LINE__)

int main() try
{
	if (std::filesystem::exists("database.db")) return 2;
	dataread::Data d;
	d.ini();
	CHECK(d.lists.empty() && !d.nameRandom().empty() && !d.nameOut().empty());
	for (auto invalid : {L"", L" ", L"a b", L"lists", L"defaultList", L"Alast", L"Aleft"})
		CHECK(!d.canCreate(invalid));
	const std::wstring title = L"三'班";
	const std::wstring secret = std::wstring(40, L'x') + L"'甲";
	CHECK(d.createList(title, L"甲 乙\r\n丙 O'Neil", secret, true));
	CHECK(!d.createList(title, L"丁", L"", false));
	CHECK(!d.updateList(L" ", secret, false));
	CHECK(!d.updateList(L"丁", L"bad", false));
	CHECK(!d.updateList(L"", L"bad", true));
	CHECK(d.createList(L"B", L"张三", L"", false));
	d.changeDefaultList(L"B");
	CHECK(d.defaultNames.size() == 1 && d.nameOut() == L"张三");
	CHECK(!d.updateList(L"李四", L"", false));
	d.changeDefaultList(title);
	{
		sqlite::Sql sql(L"database.db");
		CHECK(sql.value(L"SELECT password FROM list_table WHERE name=?", title) != secret);
		sql.put(title + L"last", L"乙 乙 已删除 甲");
		sql.put(L"Blah", L"unrelated");
		sql.run(L"CREATE TRIGGER fail BEFORE INSERT ON list_table WHEN NEW.name='lists' BEGIN SELECT RAISE(ABORT,'test'); END");
		bool failed = false;
		try { d.createList(L"C", L"李四", L"", false); }
		catch (const std::exception&) { failed = true; }
		CHECK(failed && sql.get(L"C").empty());
		sql.run(L"DROP TRIGGER fail");
	}
	d.ini();
	for (int i = 0; i < 25; ++i)
	{
		std::multiset<std::wstring> round;
		for (int j = 0; j < 4; ++j) round.insert(d.nameOut());
		CHECK(round == std::multiset<std::wstring>(d.defaultNames.begin(),d.defaultNames.end()));
		CHECK(d.nameOut() == L"抽完一轮");
	}
	d.saveHistory();
	CHECK(d.updateList(L"新名字", secret, false));
	CHECK(d.nameOut() == L"新名字");
	CHECK(d.updateList(L"", secret, true));
	d.ini();
	CHECK(d.defaultList == L"B");
	CHECK(d.updateList(L"", L"", true));
	CHECK(d.lists.empty() && d.defaultList.empty());
	CHECK(d.createList(L"old", L"test", L"", true));
	{
		sqlite::Sql sql(L"database.db");
		sql.run(L"UPDATE list_table SET password='legacy' WHERE name='old'");
		CHECK(sql.get(L"Blah") == L"unrelated");
	}
	CHECK(d.updateList(L"changed", L"legacy", false));
	CHECK(d.updateList(L"", L"legacy", true));
	std::cout << "Data regression tests passed\n";
	return 0;
}
catch (const std::exception& e)
{
	std::cerr << e.what() << '\n';
	return 1;
}
