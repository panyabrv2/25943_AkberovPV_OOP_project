#include "checks.h"

namespace checks {
const std::vector<Case> registration{
    {"roster.names", [] {
        Tournament cup;
        const auto id = cup.addParticipant(L"  Ёлка  ");
        require(cup.participant(id).name == L"Ёлка", "trim");
        rejects<ValidationError>([&] { cup.addParticipant(L"ёЛКА"); });
        for (auto bad : {L" ", L"строка\nвторая", L""})
            rejects<ValidationError>([&] { cup.addParticipant(bad); });
        rejects<ValidationError>([&] { cup.addParticipant(std::wstring(41, L'а')); });
        cup.addParticipant(std::wstring(40, L'я'));
    }},
    {"roster.identity", [] {
        Tournament cup;
        const auto id = cup.addParticipant(L"A");
        cup.removeParticipant(id);
        const auto next = cup.addParticipant(L"B");
        require(next != id, "reused id");
        rejects<NotFoundError>([&] { cup.participant(id); });
        rejects<NotFoundError>([&] { cup.renameParticipant(id, L"C"); });
    }},
    {"roster.limits", [] {
        Tournament cup;
        rejects<StateError>([&] { cup.generateSchedule(); });
        for (int i = 0; i < 32; ++i) cup.addParticipant(std::to_wstring(i));
        rejects<StateError>([&] { cup.addParticipant(L"33"); });
    }},
    {"roster.lock", [] {
        auto cup = scheduled(2);
        rejects<StateError>([&] { cup.generateSchedule(); });
        rejects<StateError>([&] { cup.removeParticipant(1); });
        rejects<StateError>([&] { cup.addParticipant(L"3"); });
        rejects<ValidationError>([&] { cup.renameParticipant(1, L"2"); });
        cup.renameParticipant(1, L"3");
        require(cup.participant(1).name == L"3", "rename");
    }}
};
} // namespace checks
