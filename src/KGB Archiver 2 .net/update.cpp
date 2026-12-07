//#include "stdafx.h"
#include "../language.h"

namespace KGBArchiver2net{
	using namespace System;
	using namespace System::IO;
	using namespace System::Net;
	using namespace System::Text;
	using namespace System::Diagnostics;

	//The update check was removed: its server (kgbarchiver.sourceforge.net) is gone and nothing may contact the old
	//project sites. The function stays only so that the (hidden) "check now" button of the options dialog still builds.
	bool checkForUpdates(bool silent=false){
		return false;
	}
};
