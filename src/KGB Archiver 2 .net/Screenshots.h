// Screenshots.h - hidden command line switch of the main application:
//     "KGB Archiver 2 .net.exe" --kgb-screenshots <outdir> [--dpi <n>]
// Creates every form with sample data, captures it into <outdir>\main_<form>_<theme>.png and exits.
// Does not read or write the user settings, does not compress or extract anything.
// (KGB_THEME=light|dark selects the theme, KGB_LANG=pl the language.)
#pragma once

namespace KGBArchiver2net {

	ref class Shooter abstract sealed {
	public:
		static String ^SampleDir(){
			String ^dir = Path::Combine(Environment::GetEnvironmentVariable(L"TEMP"), L"kgb_sample");
			try{
				Directory::CreateDirectory(dir);
				cli::array<String^> ^folders = gcnew cli::array<String^>{L"Documents", L"Pictures", L"Music", L"Projects"};
				for each(String ^d in folders)
					Directory::CreateDirectory(Path::Combine(dir, d));
				cli::array<String^> ^names = gcnew cli::array<String^>{L"report.docx", L"budget.xlsx", L"notes.txt", L"holiday.jpg", L"backup.zip", L"README.md", L"setup.exe", L"song.mp3"};
				int sizes[] = {48213, 1230044, 1537, 3481920, 98123440, 4096, 770000, 5242880};
				for(int i = 0; i < names->Length; ++i){
					String ^f = Path::Combine(dir, names[i]);
					if(!File::Exists(f)){
						FileStream ^fs = gcnew FileStream(f, FileMode::Create);
						fs->SetLength(sizes[i]);
						fs->Close();
					}
				}
			}catch(Exception ^){}
			return dir + L"\\";
		}

		static void PostMain(Form ^f){
			Form1 ^m = dynamic_cast<Form1^>(f);
			m->shotPrepare();
			KgbUi::Shots::Pump(300);
			cli::array<String^> ^names = gcnew cli::array<String^>{L"menu_edit", L"menu_view", L"menu_theme", L"menu_context"};
			for(int i = 0; i < 4; ++i){
				try{
					ToolStripDropDown ^dd = m->shotDropDown(i);
					KgbUi::Shots::Pump(500);
					KgbUi::Shots::CaptureWindow(dd, names[i]);
				}catch(Exception ^){}
				m->shotCloseMenus();
				KgbUi::Shots::Pump(300);
			}
			m->shotPrepare();
		}
		static void PostNew(Form ^f){
			newArchive ^n = dynamic_cast<newArchive^>(f);
			n->cAlgorithm->SelectedIndex = 8; //PAQ8L
			n->cLevel->SelectedIndex = 5;
			n->lFiles->Items->Add(L"holiday.jpg");
			n->Refresh();
		}
		static void PostNewAdv(Form ^f){
			newArchive ^n = dynamic_cast<newArchive^>(f);
			n->cAlgorithm->SelectedIndex = 8;
			n->tabs->SelectedIndex = 1;
			n->Refresh();
		}
		static void PostNewFiles(Form ^f){
			newArchive ^n = dynamic_cast<newArchive^>(f);
			n->cAlgorithm->SelectedIndex = 8;
			n->tabs->SelectedIndex = 2;
			n->Refresh();
		}
		static void PostOptions(Form ^f){
			Options ^o = dynamic_cast<Options^>(f);
			o->cSaveState->Checked = true;
			o->cArchiveTree->Checked = true;
			o->cFileGroups->Checked = true;
			o->nRecentItemsCount->Value = 10;
			o->Refresh();
		}
		static void PostOptions2(Form ^f){
			Options ^o = dynamic_cast<Options^>(f);
			o->tMain->SelectedIndex = 1;
			o->Refresh();
		}
		static void PostOptions3(Form ^f){
			Options ^o = dynamic_cast<Options^>(f);
			o->tMain->SelectedIndex = 2;
			o->Refresh();
		}
		static void PostAbout(Form ^f){ f->Refresh(); }

		//the language list as the real application fills it (mOptions_Click): the culture folders next to the exe
		static void FillLanguages(Options ^o){
			ArrayList ^languages = getLanguages();
			for(int i = 0; i < languages->Count; ++i)
				o->cLang->Items->Add(dynamic_cast<CultureInfo^>(languages[i])->NativeName);
			CultureInfo ^ci;
			try{ ci = gcnew CultureInfo(settings::general::language); }catch(Exception ^){ ci = gcnew CultureInfo(0x09); }
			o->cLang->Text = ci->NativeName;
		}

		static int Run(String ^outdir, int dpi){
			KgbUi::Pal::Offscreen = true;   //nothing on the visible screen, no focus changes
			KgbUi::Shots::OutDir = outdir;
			KgbUi::Shots::App = L"main";
			KgbUi::Shots::SimDpi = dpi;
			Directory::CreateDirectory(outdir);
			String ^lang = Environment::GetEnvironmentVariable(L"KGB_LANG");
			if(lang != nullptr && lang->ToLowerInvariant() == L"pl")
				settings::general::language = 0x0415;
			String ^dir = SampleDir();

			//main window (its icon is used by the dialogs, so the object stays alive for the whole run)
			Form1 ^keep = gcnew Form1();
			{
				Form1 ^f = gcnew Form1();
				f->args = gcnew cli::array<String^>(1){dir};
				KgbUi::Shots::Capture(f, L"main", gcnew Action<Form^>(&Shooter::PostMain));
			}
			//new archive dialog (PAQ8L selected)
			for(int page = 0; page < 3; ++page){
				newArchive ^n = gcnew newArchive();
				n->curDir = dir;
				n->tDestination->Text = dir + L"Documents.kgb";
				n->lFiles->Items->Add(L"Documents/");
				n->lFiles->Items->Add(L"report.docx");
				n->lFiles->Items->Add(L"budget.xlsx");
				n->lFiles->Items->Add(L"notes.txt");
				Action<Form^> ^act;
				if(page == 0) act = gcnew Action<Form^>(&Shooter::PostNew);
				else if(page == 1) act = gcnew Action<Form^>(&Shooter::PostNewAdv);
				else act = gcnew Action<Form^>(&Shooter::PostNewFiles);
				KgbUi::Shots::Capture(n, page == 0 ? L"newarchive" : (page == 1 ? L"newarchive_advanced" : L"newarchive_files"), act);
			}
			//extract dialog
			{
				Extract ^x = gcnew Extract();
				x->tDestination->Text = dir + L"Documents\\";
				x->lFiles->Items->Add(L"report.docx");
				x->lFiles->Items->Add(L"budget.xlsx");
				x->lFiles->Items->Add(L"notes.txt");
				KgbUi::Shots::Capture(x, L"extract");
			}
			//options (three tabs)
			for(int page = 0; page < 3; ++page){
				Options ^o = gcnew Options();
				FillLanguages(o);
				Action<Form^> ^act;
				if(page == 0) act = gcnew Action<Form^>(&Shooter::PostOptions);
				else if(page == 1) act = gcnew Action<Form^>(&Shooter::PostOptions2);
				else act = gcnew Action<Form^>(&Shooter::PostOptions3);
				KgbUi::Shots::Capture(o, page == 0 ? L"options" : (page == 1 ? L"options_filemanager" : L"options_shell"), act);
			}
			//about
			KgbUi::Shots::Capture(gcnew About(), L"about", gcnew Action<Form^>(&Shooter::PostAbout));
			//properties
			{
				properties ^p = gcnew properties();
				p->tFilename->Text = L"holiday.jpg";
				p->lType->Text = L"JPEG image";
				p->dtCreated->Value = DateTime(2026, 11, 3, 18, 20, 5);
				p->dtModified->Value = DateTime(2026, 11, 28, 9, 41, 30);
				p->dtAccessed->Value = DateTime(2026, 12, 6, 21, 2, 11);
				p->cArchive->Checked = true;
				try{
					SHFILEINFO shfi;
					memset(&shfi, 0, sizeof(shfi));
					SHGetFileInfo(L"x.jpg", FILE_ATTRIBUTE_NORMAL, &shfi, sizeof(shfi), SHGFI_ICON | SHGFI_USEFILEATTRIBUTES | SHGFI_LARGEICON);
					if(shfi.hIcon != NULL)
						p->pIcon->Image = System::Drawing::Icon::FromHandle(IntPtr(shfi.hIcon))->ToBitmap();
				}catch(Exception ^){}
				KgbUi::Shots::Capture(p, L"properties");
			}
			//information
			{
				information ^i = gcnew information();
				i->lType->Text = L"KGB";
				i->lVersion->Text = L"v3 (KGB3, 16 MiB)";
				i->lNumFiles->Text = L"128";
				i->lBeforeSize->Text = L"256.4MB";
				i->lCompressed->Text = L"61.8MB";
				i->lRatio->Text = L"24.1%";
				i->lAlgorithm->Text = L"PAQ8L";
				i->lLevel->Text = L"5";
				i->lPassword->Text = L"AES-256-GCM";
				KgbUi::Shots::Capture(i, L"information");
			}
			//password
			KgbUi::Shots::Capture(gcnew passwd(), L"password");
			//overwrite
			{
				overwrite ^o = gcnew overwrite();
				o->gExisting->Text += L"holiday.jpg";
				o->lExistSize->Text = L"3.3MB";
				o->lExistModified->Text = L"2026-11-28 09:41";
				o->lNewSize->Text = L"3.4MB";
				o->lNewModified->Text = L"2026-12-06 21:02";
				try{
					SHFILEINFO shfi;
					memset(&shfi, 0, sizeof(shfi));
					SHGetFileInfo(L"x.jpg", FILE_ATTRIBUTE_NORMAL, &shfi, sizeof(shfi), SHGFI_ICON | SHGFI_USEFILEATTRIBUTES | SHGFI_LARGEICON);
					if(shfi.hIcon != NULL){
						o->pExisting->Image = System::Drawing::Icon::FromHandle(IntPtr(shfi.hIcon))->ToBitmap();
						o->pNew->Image = o->pExisting->Image;
					}
				}catch(Exception ^){}
				KgbUi::Shots::Capture(o, L"overwrite");
			}
			//column selection
			{
				ColumnSelect ^c = gcnew ColumnSelect();
				c->cFilename->Checked = true; c->cSize->Checked = true; c->cType->Checked = true;
				c->cLastmodified->Checked = true; c->cAttributes->Checked = true;
				KgbUi::Shots::Capture(c, L"columns");
			}
			return 0;
		}
	};
}
