#include "../Plugin/src/LockManager.h"

#include <cassert>
#include <cstdint>

int main()
{
	using DontTouchMyFavs::LockManager;

	auto& manager = LockManager::GetSingleton();
	manager.Clear();

	manager.Lock(0x12345678, 0x9ABCDEF0);
	assert(manager.IsLocked(0x12345678, 0x9ABCDEF0));
	assert(!manager.CanTransfer(0x12345678, 0x9ABCDEF0, 10, 1));

	manager.SetMinimum(0x12345678, 0x9ABCDEF0, 3);
	assert(!manager.CanTransfer(0x12345678, 0x9ABCDEF0, 10, 8));
	assert(manager.CanTransfer(0x12345678, 0x9ABCDEF0, 10, 7));

	manager.Unlock(0x12345678, 0x9ABCDEF0);
	assert(!manager.IsLocked(0x12345678, 0x9ABCDEF0));
	assert(manager.CanTransfer(0x12345678, 0x9ABCDEF0, 10, 10));
}
