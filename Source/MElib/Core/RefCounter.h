#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Utilities.h"

#include "MElib/Internal/MElibVerify.h"

#include <atomic>
#include <memory>

namespace MElib {

	class RefCounter : public NonCopyable
	{
	public:
		RefCounter() = default;
		virtual ~RefCounter() = default;

		// #TODO test Unmanaged mode
		//static constexpr bool IsUnmanaged = false;

	public:
		uint64 GetRefCount() const { return m_Count.load(); }
		uint64 IncreaseRef() { return ++m_Count; }
		uint64 DecreaseRef()
		{
			const uint64 result = --m_Count;
			if (result == 0)
				delete this;
			return result;
		}
	private:
		std::atomic<uint64> m_Count = 0;
	};

	class RefAndWeakCounter : public NonCopyable
	{
	public:
		class ControlBlock : public NonCopyable
		{
		public:
			ControlBlock() = default;
			ControlBlock(RefAndWeakCounter* instance)
				: m_Instance(instance) {}
			virtual ~ControlBlock() = default;

			template<typename T>
			struct Allocation;

		public:
			uint64 GetRefCount() { return m_Count.load(); }

			uint64 IncreaseRef()
			{
				const auto result = ++m_Count;
				IncreaseWeakRef();
				return result;
			}

			uint64 DecreaseRef()
			{
				const auto result = --m_Count;
				if (result == 0)
				{
					m_Instance->~RefAndWeakCounter();
					m_Instance = nullptr;
				}
				DecreaseWeakRef();
				return result;
			}

			uint64 IncreaseWeakRef()
			{
				return ++m_WeakCount;
			}

			uint64 DecreaseWeakRef()
			{
				const auto result = --m_WeakCount;
				if (result == 0)
				{
					_MElib_VERIFY(GetRefCount() == 0, "DecreaseWeakRef was called to often.");
					delete this;
				}
				return result;
			}

			RefAndWeakCounter* GetInstance() { return m_Instance; }

		private:
			std::atomic<uint64> m_Count = 0;
			std::atomic<uint64> m_WeakCount = 0;
			RefAndWeakCounter* m_Instance = nullptr;
		};

	public:
		RefAndWeakCounter() = default;
		RefAndWeakCounter(ControlBlock* controlBlock)
			: m_ControlBlock(controlBlock) {}
		virtual ~RefAndWeakCounter() = default;

	public:
		uint64 GetRefCount()     { return m_ControlBlock->GetRefCount(); }
		uint64 IncreaseRef()     { return m_ControlBlock->IncreaseRef(); }
		uint64 DecreaseRef()     { return m_ControlBlock->DecreaseRef(); }
		uint64 IncreaseWeakRef() { return m_ControlBlock->IncreaseWeakRef(); }
		uint64 DecreaseWeakRef() { return m_ControlBlock->DecreaseWeakRef(); }

		ControlBlock* GetControlBlock() { return m_ControlBlock; }
		void SetControlBlock(ControlBlock* controlBlock) { m_ControlBlock = controlBlock; }

	private:
		ControlBlock* m_ControlBlock = nullptr;
		friend class ControlBlock;
	};

	template<typename T>
	struct RefAndWeakCounter::ControlBlock::Allocation
	{
		ControlBlock CB;
		alignas(T) char Obj[sizeof(T)];

		template<typename... TArgs>
		Allocation(TArgs&&... args)
			: CB({})
		{
			auto* obj = static_cast<T*>(static_cast<void*>(&Obj));
			CB.m_Instance = obj;

			if constexpr (std::constructible_from<T, ControlBlock*, TArgs...>)
			{
				std::construct_at(obj, &CB, std::forward<TArgs>(args)...);
				_MElib_VERIFY(obj->m_ControlBlock != nullptr, "User constructor failed to set control block");
			}
			else
			{
				std::construct_at(obj, std::forward<TArgs>(args)...);
				obj->SetControlBlock(&CB);
			}
		}

		T* GetObject()
		{
			return static_cast<T*>(static_cast<void*>(&Obj));
		}

	};

}
