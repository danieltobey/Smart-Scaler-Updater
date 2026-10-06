#pragma once

#include <QString>
#include <array>
#include <compare>
#include <optional>

namespace ssu {

// A Windows file version: four 16-bit numbers, compared in order (spec 03 L3).
struct Version {
    std::array<quint16, 4> parts{};

    auto operator<=>(const Version &) const = default;

    // "310.9.1.0"
    QString toString() const;
    // As the vendor numbers it, short (spec 03 L4): at least three numbers,
    // trailing zeros dropped; the fourth is left out when it is a build number.
    QString toShortString(bool fourthIsBuild) const;

    static std::optional<Version> fromString(QStringView text);
};

} // namespace ssu
