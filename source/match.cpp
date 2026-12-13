#include "match.h"
#include "errors.h"
#include <array>
#include <ostream>

namespace tournament {

namespace {
bool validTime(const std::wstring& time) {
    if (time.size() != 16 || time[4] != L'-' || time[7] != L'-' ||
        time[10] != L' ' || time[13] != L':') {
        return false;
    }
    for (std::size_t i = 0; i < time.size(); ++i) {
        if (i != 4 && i != 7 && i != 10 && i != 13 &&
            (time[i] < L'0' || time[i] > L'9')) {
            return false;
        }
    }

    const int year = std::stoi(time.substr(0, 4));
    const int month = std::stoi(time.substr(5, 2));
    const int day = std::stoi(time.substr(8, 2));
    const int hour = std::stoi(time.substr(11, 2));
    const int minute = std::stoi(time.substr(14, 2));
    if (year < 1 || month < 1 || month > 12 || day < 1 || hour > 23 || minute > 59) {
        return false;
    }
    constexpr std::array<int, 12> days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return day <= days[month - 1] + (month == 2 && leap ? 1 : 0);
}

} // namespace

Score::Score(int home, int away) : home_(home), away_(away) {
    if (home < 0 || away < 0 || home > maxGoals || away > maxGoals) {
        throw ValidationError(L"счёт каждой стороны должен быть от 0 до 99.");
    }
}

std::ostream& operator<<(std::ostream& out, const Score& score) {
    return out << score.home_ << ':' << score.away_;
}

std::optional<Score> parseScore(const std::wstring& home, const std::wstring& away) {
    if (home.empty() && away.empty()) return std::nullopt;
    for (const auto* field : {&home, &away}) {
        if (field->empty() || field->size() > 2 || field->find_first_not_of(L"0123456789") != std::wstring::npos)
            throw ValidationError(L"Укажите оба числа счёта от 0 до 99.");
    }
    return Score(std::stoi(home), std::stoi(away));
}

void validateMatchTime(const std::wstring& iso) {
    if (!iso.empty() && !validTime(iso)) {
        throw ValidationError(L"укажите существующую дату и время матча.");
    }
}

std::wstring displayMatchTime(const std::wstring& iso) {
    if (iso.empty()) return {};
    validateMatchTime(iso);
    return iso.substr(8, 2) + L"." + iso.substr(5, 2) + L"." + iso.substr(0, 4) + iso.substr(10);
}

std::wstring parseMatchTime(const std::wstring& text) {
    if (text.empty()) return {};
    if (text.size() != 16 || text[2] != L'.' || text[5] != L'.' || text[10] != L' ' ||
        text[13] != L':') {
        throw ValidationError(L"введите дату и время в формате ДД.ММ.ГГГГ ЧЧ:ММ.");
    }
    const auto iso = text.substr(6, 4) + L"-" + text.substr(3, 2) + L"-" + text.substr(0, 2) + text.substr(10);
    validateMatchTime(iso);
    return iso;
}

} // namespace tournament
