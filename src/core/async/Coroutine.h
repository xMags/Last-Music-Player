#pragma once

#include <QCoreApplication>
#include <QFuture>
#include <QPromise>
#include <QtConcurrentRun>

#include <coroutine>
#include <exception>
#include <optional>
#include <type_traits>
#include <utility>

// Lets a function that returns a QFuture<T> wait with co_await for other
// futures, for work made of many requests in a row:
//
//   QFuture<Result<int>> count(net::IHttpTransport& transport, QUrl address)
//   {
//       const Result<net::HttpResponse> answer = co_await transport.send(...);
//       co_return answer ? ... : answer.failure();
//   }
//
// The function runs on after a wait where the awaited future finished: for a
// request, on the thread of its transport. inBackground() comes back to the
// main thread.
//
// Parameters are kept for the whole run only when taken by value, so a
// coroutine takes references only to what outlives every request (the
// transport). When an awaited future is cancelled the function never runs on:
// its variables are destroyed and its own future is cancelled.
namespace lmp::core::async {

template <typename T>
class FutureAwaiter {
public:
    explicit FutureAwaiter(QFuture<T> future)
        : m_future(std::move(future))
    {
    }

    [[nodiscard]] bool await_ready() const { return m_future.isFinished() && !m_future.isCanceled(); }

    void await_suspend(std::coroutine_handle<> waiting)
    {
        // Running on may end the coroutine, and this object with it, before then() returns.
        QFuture<T> future = std::move(m_future);
        future
            .then([this, waiting](const T& value) {
                m_value.emplace(value);
                waiting.resume();
            })
            .onCanceled([waiting]() { waiting.destroy(); });
    }

    [[nodiscard]] T await_resume() { return m_value ? std::move(*m_value) : m_future.result(); }

private:
    QFuture<T> m_future;
    std::optional<T> m_value;
};

template <typename T>
class FuturePromise {
public:
    FuturePromise() { m_promise.start(); }

    [[nodiscard]] QFuture<T> get_return_object() { return m_promise.future(); }
    [[nodiscard]] std::suspend_never initial_suspend() const noexcept { return {}; }
    [[nodiscard]] std::suspend_never final_suspend() const noexcept { return {}; }

    void return_value(T value)
    {
        m_promise.addResult(std::move(value));
        m_promise.finish();
    }

    void unhandled_exception()
    {
        m_promise.setException(std::current_exception());
        m_promise.finish();
    }

    template <typename U>
    [[nodiscard]] FutureAwaiter<U> await_transform(QFuture<U> future)
    {
        return FutureAwaiter<U>(std::move(future));
    }

private:
    QPromise<T> m_promise;
};

// Runs `work` on the thread pool; the answer arrives on the main thread. For
// reading or writing large answers. `work` holds copies only.
template <typename Work>
[[nodiscard]] auto inBackground(Work work)
{
    using Output = std::invoke_result_t<Work>;
    return QtConcurrent::run(std::move(work)).then(QCoreApplication::instance(), [](const Output& result) {
        return result;
    });
}

} // namespace lmp::core::async

template <typename T, typename... Arguments>
struct std::coroutine_traits<QFuture<T>, Arguments...> {
    using promise_type = lmp::core::async::FuturePromise<T>;
};
