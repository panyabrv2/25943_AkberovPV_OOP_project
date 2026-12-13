#pragma once

#include "cup.h"
#include <filesystem>
#include <sstream>

namespace tournament {

/// shared steps for text and html
class ReportBuilder {
public:
    virtual ~ReportBuilder() = default;
    virtual void begin(const Tournament& cup) = 0;
    virtual void addStanding(int position, const Standing& row) = 0;
    virtual void beginSchedule() = 0;
    virtual void addMatch(const Match& match, const Participant& home, const Participant& away) = 0;
    virtual std::string finish() = 0;
protected:
    std::ostringstream out_;
};

class TextReportBuilder final : public ReportBuilder {
public:
    void begin(const Tournament& cup) override;
    void addStanding(int position, const Standing& row) override;
    void beginSchedule() override;
    void addMatch(const Match& match, const Participant& home, const Participant& away) override;
    std::string finish() override;
};

class HtmlReportBuilder final : public ReportBuilder {
public:
    void begin(const Tournament& cup) override;
    void addStanding(int position, const Standing& row) override;
    void beginSchedule() override;
    void addMatch(const Match& match, const Participant& home, const Participant& away) override;
    std::string finish() override;
};

/// build a utf-8 report
std::string buildReport(const Tournament& cup, ReportBuilder& builder);
void exportHtml(const Tournament& cup, const std::filesystem::path& path);

} // namespace tournament
