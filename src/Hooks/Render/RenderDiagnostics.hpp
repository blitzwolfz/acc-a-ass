#pragma once

namespace RenderDiagnostics {

	std::string GameApiSetting();

	void LogGraphicsSetup();

	std::string DescribeCode(const void* address);

	bool LooksHooked(const void* address);

}
