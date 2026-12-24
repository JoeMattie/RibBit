#include "songfile/format/tests/Environment.h"

#include <doctest/doctest.h>

#include <cstdio>

namespace {

/// Writes the name of each test case when it starts and its time when it ends. When the program is stopped because it
/// does not end, the last line says where it was.
class Progress final : public doctest::IReporter {
public:
    explicit Progress(const doctest::ContextOptions&) {}

    void test_case_start(const doctest::TestCaseData& test) override
    {
        if (isWanted)
            std::fprintf(stderr, "%s ... ", test.m_name);
        std::fflush(stderr);
    }
    void test_case_end(const doctest::CurrentTestCaseStats& test) override
    {
        if (isWanted)
            std::fprintf(stderr, "%.2f s\n", test.seconds);
        std::fflush(stderr);
    }

    void report_query(const doctest::QueryData&) override {}
    void test_run_start() override {}
    void test_run_end(const doctest::TestRunStats&) override {}
    void test_case_reenter(const doctest::TestCaseData&) override {}
    void test_case_exception(const doctest::TestCaseException&) override {}
    void subcase_start(const doctest::SubcaseSignature&) override {}
    void subcase_end() override {}
    void log_assert(const doctest::AssertData&) override {}
    void log_message(const doctest::MessageData&) override {}
    void test_case_skipped(const doctest::TestCaseData&) override {}

private:
    const bool isWanted = iconsequence::test::showsProgress();
};

} // namespace

REGISTER_LISTENER("progress", 1, Progress);
