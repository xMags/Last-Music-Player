#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QFuture>
#include <QList>

#include <functional>
#include <optional>

namespace lmp::ui {

// The episodes of one podcast, read in parts from its newest or its oldest one.
// The source counts them from the newest, so the oldest first are read from the
// back. Knows what to ask for next; asking is the page's.
class PodcastEpisodes {
public:
    enum class Order { NewestFirst, OldestFirst };

    // The episodes from `offset` on, at most `limit` of them.
    struct Part {
        int offset = 0;
        int limit = 0;

        friend bool operator==(const Part&, const Part&) = default;
    };

    using Answer = core::Result<core::catalog::Detail>;
    // Asks a podcast's source for a part. One that knows no parts answers with all of them.
    using Reader =
        std::function<QFuture<Answer>(const core::account::LibraryArtistIdentity& podcast, const Part& part)>;

    static constexpr int PartSize = 50;

    [[nodiscard]] Order order() const { return m_order; }
    // The next part; nothing once all are here.
    [[nodiscard]] std::optional<Part> next() const;
    // Takes in the answer to `part`, which was next().
    void add(const Part& part, const core::catalog::Detail& answer);
    // Turns the list around. What is here stays when it is all there is.
    void turn();

    [[nodiscard]] const QList<core::Track>& episodes() const { return m_episodes; }
    // How many there are, here or not.
    [[nodiscard]] int total() const;
    // Whether turn() can work: the source must say how many there are.
    [[nodiscard]] bool canTurn() const { return total() > 1 && (m_isComplete || m_total > 0); }

private:
    void append(const QList<core::Track>& episodes);

    Order m_order = Order::NewestFirst;
    QList<core::Track> m_episodes;
    // How many of the source's are read, counted from the end the list begins at.
    int m_readCount = 0;
    int m_total = 0;
    bool m_isComplete = false;
};

} // namespace lmp::ui
