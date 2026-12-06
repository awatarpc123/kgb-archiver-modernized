//#include "stdafx.h"
#include "../language.h"

namespace KGBArchiver2net{
	using namespace System;
	using namespace System::IO;
	using namespace System::Net;
	using namespace System::Text;
	using namespace System::Diagnostics;

	//.NET Core: HttpWebRequest/WebRequest.Create are obsolete (SYSLIB0014), HttpClient replaces them
	bool checkForUpdates(bool silent=false){
		String ^buffer;

		try{
			System::Net::Http::HttpClient ^http = gcnew System::Net::Http::HttpClient();
			http->Timeout = TimeSpan(0, 0, 30);
			http->DefaultRequestHeaders->UserAgent->ParseAdd(String::Format(L"KGBArchiver/{0}", Application::ProductVersion));
			buffer = http->GetStringAsync(L"http://kgbarchiver.sourceforge.net/update.txt")->Result;
			delete http;
		}catch(Exception ^e){
			if(!silent)
				MessageBox::Show(e->Message, L"KGB Archiver 2");
			return false;
		}

		if(buffer->Length < 3 || buffer->Substring(0, 3) != gcnew String(L"KGB")){
			if(!silent)
				MessageBox::Show(getString("InternalServerError"), L"KGB Archiver 2");
			return false;
		}else{
			if((gcnew Version(buffer->Substring(3))) > (gcnew Version(Application::ProductVersion))){
				if(MessageBox::Show(getString("UpdateFound"), L"KGB Archiver 2", MessageBoxButtons::YesNo) == DialogResult::Yes){

					//TODO: AUTOMATIC UPDATE

					{ Diagnostics::ProcessStartInfo ^u = gcnew Diagnostics::ProcessStartInfo(L"http://sourceforge.net/project/showfiles.php?group_id=162546"); u->UseShellExecute = true; Diagnostics::Process::Start(u); }
				}
			}else if(!silent){
					MessageBox::Show(getString("NoUpdates"), L"KGB Archiver 2");
			}
			return true;
		}
	}
};
