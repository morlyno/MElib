#include "MElibVerify.h"

#include "MElib/Core/Core.h"

#include <stdio.h>
#include <stdlib.h>

#ifdef ME_PLATFORM_WINDOWS
	#ifndef WIN32_LEAN_AND_MEAN
		#define WIN32_LEAN_AND_MEAN
	#endif
	#include <Windows.h>
#endif

namespace MElib::_Internal {

	void ReportError(const char* message)
	{
#ifdef ME_PLATFORM_WINDOWS
		if (::IsDebuggerPresent())
		{
			OutputDebugStringA(message);
		}
#endif

		printf("%s\n", message);
		ME_DEBUG_BREAK();
		abort();
	}

}
