#pragma once
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace sn
{
	// keeps a slot alive, destroying it disconnects
	using Connection = std::shared_ptr<void>;

	template <typename... Args>
	class Signal
	{
		public:
			using Slot = std::function<void(Args...)>;
			Signal() = default;
			Signal(const Signal &) = delete;
			Signal &operator=(const Signal &) = delete;

			[[nodiscard]] Connection connect(Slot slot)
			{
				auto stored = std::make_shared<Slot>(std::move(slot));
				std::erase_if(m_slots, [](const std::weak_ptr<Slot> &known) { return known.expired(); });
				m_slots.push_back(stored);
				return stored;
			}

			void emit(Args... args) const
			{
				// slots may connect or disconnect while running
				const std::vector<std::weak_ptr<Slot>> slots = m_slots;
				for (const std::weak_ptr<Slot> &weak : slots)
				{
					if (const std::shared_ptr<Slot> slot = weak.lock())
					{
						(*slot)(args...);
					}
				}
			}

		private:
			std::vector<std::weak_ptr<Slot>> m_slots;
	};
}
