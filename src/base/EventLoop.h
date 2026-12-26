#pragma once
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <vector>

namespace sn
{
	class Timer;

	class EventLoop
	{
		public:
			using Clock = std::chrono::steady_clock;
			static EventLoop &instance();
			// callable from any thread, runs on the main thread
			void post(std::function<void()> task);
			// called from any thread when a task was posted
			void setWakeHandler(std::function<void()> handler);
			// runs posted tasks and due timers
			void process();
			// time until the next timer, nothing when idle
			std::optional<int> nextDelay() const;
			// waits up to the given time for work and processes it
			void processFor(int milliseconds);

		private:
			friend class Timer;
			std::vector<Timer *> m_timers; // main thread only
			mutable std::mutex m_mutex;
			std::condition_variable m_wake;
			std::vector<std::function<void()>> m_tasks;
			std::function<void()> m_wakeHandler;
	};

	// single shot timer, main thread only
	class Timer
	{
		public:
			Timer(int interval, std::function<void()> callback);
			~Timer();
			Timer(const Timer &) = delete;
			Timer &operator=(const Timer &) = delete;
			void setInterval(int milliseconds) { m_interval = milliseconds; }
			void start();
			void stop() { m_active = false; }
			bool active() const { return m_active; }

		private:
			friend class EventLoop;
			int m_interval = 0;
			std::function<void()> m_callback;
			EventLoop::Clock::time_point m_due;
			bool m_active = false;
	};
}
