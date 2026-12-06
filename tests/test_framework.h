#pragma once

// minimal self contained test framework, no external dependencies
// std headers first, because the project headers define macros like sign, get_bit and unreachable
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

typedef struct {
    const char* suite;
    const char* name;
    void (*fn)();
    bool expect_fail; // known bug, reported as XFAIL and does not fail the run
} test_case_t;

static std::vector<test_case_t>& test_registry(){
    static std::vector<test_case_t> registry;
    return registry;
}

static int  test_current_failures = 0;
static int  test_total_checks     = 0;

struct TestRegistrar {
    TestRegistrar(const char* suite, const char* name, void (*fn)(), bool expect_fail){
        test_registry().push_back({ suite, name, fn, expect_fail });
    }
};

#define TEST(suite, name) \
    static void test_##suite##_##name(); \
    static TestRegistrar registrar_##suite##_##name(#suite, #name, test_##suite##_##name, false); \
    static void test_##suite##_##name()

// a test for a known bug: expected to fail, flips to XPASS (reported) once the bug is fixed
#define TEST_KNOWN_BUG(suite, name) \
    static void test_##suite##_##name(); \
    static TestRegistrar registrar_##suite##_##name(#suite, #name, test_##suite##_##name, true); \
    static void test_##suite##_##name()

static void test_report_failure(const char* file, int line, const char* text){
    test_current_failures++;
    printf("    %s:%d: check failed: %s\n", file, line, text);
}

#define CHECK(cond) \
    do{ test_total_checks++; if(!(cond)) test_report_failure(__FILE__, __LINE__, #cond); }while(0)

#define CHECK_EQ(actual, expected) \
    do{ \
        test_total_checks++; \
        long long a_ = (long long)(actual), e_ = (long long)(expected); \
        if(a_ != e_){ \
            char buf_[256]; \
            snprintf(buf_, sizeof(buf_), "%s == %s (actual %lld, expected %lld)", #actual, #expected, a_, e_); \
            test_report_failure(__FILE__, __LINE__, buf_); \
        } \
    }while(0)

// for bitboards, prints hex
#define CHECK_EQ_U64(actual, expected) \
    do{ \
        test_total_checks++; \
        unsigned long long a_ = (unsigned long long)(actual), e_ = (unsigned long long)(expected); \
        if(a_ != e_){ \
            char buf_[256]; \
            snprintf(buf_, sizeof(buf_), "%s == %s (actual 0x%016llX, expected 0x%016llX)", #actual, #expected, a_, e_); \
            test_report_failure(__FILE__, __LINE__, buf_); \
        } \
    }while(0)

#define CHECK_STR(actual, expected) \
    do{ \
        test_total_checks++; \
        std::string a_ = (actual), e_ = (expected); \
        if(a_ != e_){ \
            char buf_[512]; \
            snprintf(buf_, sizeof(buf_), "%s == %s (actual \"%s\", expected \"%s\")", #actual, #expected, a_.c_str(), e_.c_str()); \
            test_report_failure(__FILE__, __LINE__, buf_); \
        } \
    }while(0)

static int test_run_all(const char* filter, bool list_only){
    int passed = 0, failed = 0, xfail = 0, xpass = 0, run = 0;
    for(const test_case_t& t : test_registry()){
        std::string full = std::string(t.suite) + "." + t.name;
        if(filter && full.find(filter) == std::string::npos) continue;
        if(list_only){ printf("%s\n", full.c_str()); continue; }

        run++;
        test_current_failures = 0;
        printf("[ RUN  ] %s\n", full.c_str());
        fflush(stdout);
        t.fn();
        bool ok = test_current_failures == 0;
        if(t.expect_fail){
            if(ok){ xpass++; printf("[ XPASS] %s (known bug seems fixed, switch to TEST)\n", full.c_str()); }
            else  { xfail++; printf("[ XFAIL] %s (known bug)\n", full.c_str()); }
        }else if(ok){
            passed++; printf("[  OK  ] %s\n", full.c_str());
        }else{
            failed++; printf("[ FAIL ] %s\n", full.c_str());
        }
    }
    if(list_only) return 0;
    printf("\n%d tests: %d passed, %d failed, %d known bugs (xfail), %d xpass, %d checks\n",
           run, passed, failed, xfail, xpass, test_total_checks);
    return failed == 0 ? 0 : 1;
}
