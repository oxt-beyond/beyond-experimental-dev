// As much of googletest as one test file of the engine needs
#pragma once
#include <stdio.h>
#include <sstream>
#include <string>
#include <vector>
namespace testing {
struct Test { virtual ~Test() {} virtual void SetUp() {} virtual void TearDown() {} virtual void TestBody() = 0; };
struct Case { std::string name; Test *(*make)(); };
inline std::vector<Case>& cases() { static std::vector<Case> c; return c; }
inline int& failures() { static int n = 0; return n; }
inline std::vector<std::string>& traces() { static std::vector<std::string> t; return t; }
struct Trace { Trace(const std::string& s) { traces().push_back(s); } ~Trace() { traces().pop_back(); } };
template<class T> std::string show(const T& t) { std::ostringstream s; s << t; return s.str(); }
inline std::string show(std::nullptr_t) { return "null"; }
inline std::string show(const std::wstring& t) { char b[8]; std::string s; for (wchar_t c : t) { sprintf(b, "%04x ", (unsigned)c); s += b; } return s; }
inline std::string show(const wchar_t *t) { return show(std::wstring(t)); }
template<class T> std::string show(const std::vector<T>& t) { std::ostringstream s; for (auto& x : t) s << x << " "; return s.str(); }
struct Failure
{
	std::ostringstream s;
	Failure(int line, const std::string& what) { s << "  FAILS at line " << line; for (auto& t : traces()) s << " [" << t << "]"; s << ": " << what << " "; }
	~Failure() { failures()++; printf("%s\n", s.str().c_str()); }
	template<class T> Failure& operator<<(const T& t) { s << t; return *this; }
};
struct Register { Register(const char *a, const char *b, Test *(*m)()) { cases().push_back({std::string(a) + "." + b, m}); } };
inline int run()
{
	for (auto& c : cases()) { int before = failures(); Test *t = c.make(); t->SetUp(); t->TestBody(); t->TearDown(); delete t; printf("%s %s (%d)\n", failures() == before ? "ok" : "NOT OK", c.name.c_str(), failures() - before); fflush(stdout); }
	return failures() ? 1 : 0;
}
}
#define TEST_F(F, N) struct F##_##N : F { void TestBody() override; }; static ::testing::Register F##_##N##_r(#F, #N, []() -> ::testing::Test * { return new F##_##N; }); void F##_##N::TestBody()
#define SCOPED_TRACE(s) ::testing::Trace trace_##__COUNTER__(s)
#define EXPECT_TRUE(x) if (x) ; else ::testing::Failure(__LINE__, #x)
#define ASSERT_TRUE(x) if (x) ; else return (void)::testing::Failure(__LINE__, #x)
#define EXPECT_EQ(a, b) if ((a) == (b)) ; else ::testing::Failure(__LINE__, std::string(#a " is ") + ::testing::show(a) + " and not " + ::testing::show(b))
#define EXPECT_GT(a, b) if ((a) > (b)) ; else ::testing::Failure(__LINE__, std::string(#a " is ") + ::testing::show(a) + ", not more than " + ::testing::show(b))

#define TEST(F, N) struct F##_##N : ::testing::Test { void TestBody() override; }; static ::testing::Register F##_##N##_r(#F, #N, []() -> ::testing::Test * { return new F##_##N; }); void F##_##N::TestBody()
#define EXPECT_FALSE(x) if (!(x)) ; else ::testing::Failure(__LINE__, "not " #x)
#define ASSERT_EQ(a, b) if ((a) == (b)) ; else return (void)(::testing::Failure(__LINE__, std::string(#a " is ") + ::testing::show(a) + " and not " + ::testing::show(b)))
