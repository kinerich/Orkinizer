#pragma once

#include <QString>

#include <utility>

namespace ork {

template <typename T>
struct Result {
    T value{};
    QString error;

    bool ok() const { return error.isEmpty(); }

    static Result success(T v)
    {
        Result r;
        r.value = std::move(v);
        return r;
    }

    static Result failure(QString message)
    {
        Result r;
        r.error = std::move(message);
        return r;
    }
};

struct Status {
    QString error;

    bool ok() const { return error.isEmpty(); }

    static Status success() { return {}; }

    static Status failure(QString message)
    {
        Status s;
        s.error = std::move(message);
        return s;
    }
};

} // namespace ork
