#pragma once

namespace MElib::_Internal {

	void ReportError(const char* message);

}

#ifndef _MElib_VERIFY

#define _MElib_VERIFY(_cond, _message)           \
	if (!(_cond))                                \
	{								             \
		MElib::_Internal::ReportError(_message); \
	}

#endif
