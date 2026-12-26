#include "base/EventLoop.h"
#include <algorithm>

namespace sn
{
	EventLoop &EventLoop::instance()
	{
		static EventLoop loop;
		return loop;
	}

	void EventLoop::post(std::function<void()> task)
	{
		std::function<void()> wake;
		{
			const std::lock_guard lock(m_mutex);
			m_tasks.push_back(std::move(task));
			wake = m_wakeHandler;
		}
		m_wake.notify_all();
		if (wake)
		{
			wake();
		}
	}

	void EventLoop::setWakeHandler(std::function<void()> handler)
	{
		const std::lock_guard lock(m_mutex);
		m_wakeHandler = std::move(handler);
	}

	void EventLoop::process()
	{
		std::vector<std::function<void()>> tasks;
		{
			const std::lock_guard lock(m_mutex);
			tasks.swap(m_tasks);
		}
		for (const auto &task : tasks)
		{
			task();
		}

		const Clock::time_point now = Clock::now();
		const std::vector<Timer *> timers = m_timers;
		for (Timer *timer : timers)
		{
			// an earlier callback may have destroyed this timer
			if (std::find(m_timers.begin(), m_timers.end(), timer) == m_timers.end() || !timer->m_active || timer->m_due > now)
			{
				continue;
			}
			timer->m_active = false;
			const std::function<void()> callback = timer->m_callback;
			callback();
		}
	}

	std::optional<int> EventLoop::nextDelay() const
	{
		{
			const std::lock_guard lock(m_mutex);
			if (!m_tasks.empty())
			{
				return 0;
			}
		}
		std::optional<int> delay;
		const Clock::time_point now = Clock::now();
		for (const Timer *timer : m_timers)
		{
			if (!timer->m_active)
			{
				continue;
			}
			const auto left = std::chrono::ceil<std::chrono::milliseconds>(timer->m_due - now).count();
			const int wait = static_cast<int>(std::max<long long>(0, left));
			delay = delay ? std::min(*delay, wait) : wait;
		}
		return delay;
	}

	void EventLoop::processFor(int milliseconds)
	{
		const Clock::time_point end = Clock::now() + std::chrono::milliseconds(milliseconds);
		while (true)
		{
			process();
			const Clock::time_point now = Clock::now();
			if (now >= end)
			{
				return;
			}
			Clock::time_point until = end;
			if (const std::optional<int> delay = nextDelay())
			{
				until = std::min(until, now + std::chrono::milliseconds(*delay));
			}
			std::unique_lock lock(m_mutex);
			m_wake.wait_until(lock, until, [this] { return !m_tasks.empty(); });
		}
	}

	Timer::Timer(int interval, std::function<void()> callback): m_interval(interval), m_callback(std::move(callback))
	{
		EventLoop::instance().m_timers.push_back(this);
	}

	Timer::~Timer()
	{
		std::erase(EventLoop::instance().m_timers, this);
	}

	void Timer::start()
	{
		m_due = EventLoop::Clock::now() + std::chrono::milliseconds(m_interval);
		m_active = true;
	}
}
