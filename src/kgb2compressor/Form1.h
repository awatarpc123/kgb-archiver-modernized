#pragma once

//#include "fShutdown.h"
#include <time.h>

namespace kgb2compressor {

	using namespace System;
	using namespace System::ComponentModel;
	using namespace System::Collections;
	using namespace System::Windows::Forms;
	using namespace System::Data;
	using namespace System::Drawing;

	/// <summary>
	/// Summary for Form1
	///
	/// WARNING: If you change the name of this class, you will need to change the
	///          'Resource File Name' property for the managed resource compiler tool
	///          associated with all .resx files this class depends on.  Otherwise,
	///          the designers will not be able to interact properly with localized
	///          resources associated with this form.
	/// </summary>
	public ref class Form1 : public System::Windows::Forms::Form
	{
	public:
		bool loaded;
		Form1(void)
		{
			loaded = false;
			InitializeComponent();
			buildLayout();
			KgbUi::Theme::Register(this);
			//
			//TODO: Add the constructor code here
			//
		}
	protected:
		/// <summary>
		/// Clean up any resources being used.
		/// </summary>
		~Form1()
		{
			if (components)
			{
				delete components;
			}
		}
	private: System::Windows::Forms::GroupBox^  gFilename;
	public: System::Windows::Forms::Label^  lFilename;

	private: System::Windows::Forms::GroupBox^  gCurrentProgress;
	public: System::Windows::Forms::ProgressBar^  pCurrent;

	private: System::Windows::Forms::GroupBox^  gTotalProgress;
	public: System::Windows::Forms::ProgressBar^  pTotal;

	private: System::Windows::Forms::GroupBox^  gStatistics;
	public: System::Windows::Forms::Label^  lProjectedDesc;

	private: System::Windows::Forms::Label^  label1;
	private: System::Windows::Forms::Label^  label3;
	private: System::Windows::Forms::Label^  label5;
	private: System::Windows::Forms::Label^  label4;
	private: System::Windows::Forms::Label^  label6;
	public: System::Windows::Forms::Label^  lBefore;
	private: 
	public: System::Windows::Forms::Label^  lRatio;
	public: System::Windows::Forms::Label^  lProjected;
	public: System::Windows::Forms::Label^  lTime;
	public: System::Windows::Forms::Label^  lRemaining;

	private: System::Windows::Forms::ComboBox^  cPriority;
	public: System::Windows::Forms::CheckBox^  cShutdown;

	private: System::Windows::Forms::Button^  bCancel;
	private: System::Diagnostics::Process^  pThis;
	public: System::Windows::Forms::NotifyIcon^  iTray;
	public: System::Windows::Forms::ImageList^  iTrayList;

	private: System::ComponentModel::IContainer^  components;



	private:
		/// <summary>
		/// Required designer variable.
		/// </summary>


#pragma region Windows Form Designer generated code
		/// <summary>
		/// Required method for Designer support - do not modify
		/// the contents of this method with the code editor.
		/// </summary>
		void InitializeComponent(void)
		{
			this->components = (gcnew System::ComponentModel::Container());
			System::ComponentModel::ComponentResourceManager^  resources = (gcnew System::ComponentModel::ComponentResourceManager(Form1::typeid));
			this->gFilename = (gcnew KgbUi::KGroupBox());
			this->lFilename = (gcnew System::Windows::Forms::Label());
			this->gCurrentProgress = (gcnew KgbUi::KGroupBox());
			this->pCurrent = (gcnew KgbUi::KProgressBar());
			this->gTotalProgress = (gcnew KgbUi::KGroupBox());
			this->pTotal = (gcnew KgbUi::KProgressBar());
			this->gStatistics = (gcnew KgbUi::KGroupBox());
			this->lRemaining = (gcnew System::Windows::Forms::Label());
			this->lTime = (gcnew System::Windows::Forms::Label());
			this->lRatio = (gcnew System::Windows::Forms::Label());
			this->lProjected = (gcnew System::Windows::Forms::Label());
			this->lBefore = (gcnew System::Windows::Forms::Label());
			this->label5 = (gcnew System::Windows::Forms::Label());
			this->label4 = (gcnew System::Windows::Forms::Label());
			this->label3 = (gcnew System::Windows::Forms::Label());
			this->lProjectedDesc = (gcnew System::Windows::Forms::Label());
			this->label1 = (gcnew System::Windows::Forms::Label());
			this->label6 = (gcnew System::Windows::Forms::Label());
			this->cPriority = (gcnew System::Windows::Forms::ComboBox());
			this->cShutdown = (gcnew System::Windows::Forms::CheckBox());
			this->bCancel = (gcnew System::Windows::Forms::Button());
			this->pThis = (gcnew System::Diagnostics::Process());
			this->iTray = (gcnew System::Windows::Forms::NotifyIcon(this->components));
			this->iTrayList = (gcnew System::Windows::Forms::ImageList(this->components));
			this->gFilename->SuspendLayout();
			this->gCurrentProgress->SuspendLayout();
			this->gTotalProgress->SuspendLayout();
			this->gStatistics->SuspendLayout();
			this->SuspendLayout();
			// 
			// gFilename
			// 
			this->gFilename->AccessibleDescription = nullptr;
			this->gFilename->AccessibleName = nullptr;
			resources->ApplyResources(this->gFilename, L"gFilename");
			this->gFilename->BackgroundImage = nullptr;
			this->gFilename->Controls->Add(this->lFilename);
			this->gFilename->Font = nullptr;
			this->gFilename->Name = L"gFilename";
			this->gFilename->TabStop = false;
			// 
			// lFilename
			// 
			this->lFilename->AccessibleDescription = nullptr;
			this->lFilename->AccessibleName = nullptr;
			resources->ApplyResources(this->lFilename, L"lFilename");
			this->lFilename->AutoEllipsis = true;
			this->lFilename->Font = nullptr;
			this->lFilename->Name = L"lFilename";
			// 
			// gCurrentProgress
			// 
			this->gCurrentProgress->AccessibleDescription = nullptr;
			this->gCurrentProgress->AccessibleName = nullptr;
			resources->ApplyResources(this->gCurrentProgress, L"gCurrentProgress");
			this->gCurrentProgress->BackgroundImage = nullptr;
			this->gCurrentProgress->Controls->Add(this->pCurrent);
			this->gCurrentProgress->Font = nullptr;
			this->gCurrentProgress->Name = L"gCurrentProgress";
			this->gCurrentProgress->TabStop = false;
			// 
			// pCurrent
			// 
			this->pCurrent->AccessibleDescription = nullptr;
			this->pCurrent->AccessibleName = nullptr;
			resources->ApplyResources(this->pCurrent, L"pCurrent");
			this->pCurrent->BackgroundImage = nullptr;
			this->pCurrent->Font = nullptr;
			this->pCurrent->Name = L"pCurrent";
			// 
			// gTotalProgress
			// 
			this->gTotalProgress->AccessibleDescription = nullptr;
			this->gTotalProgress->AccessibleName = nullptr;
			resources->ApplyResources(this->gTotalProgress, L"gTotalProgress");
			this->gTotalProgress->BackgroundImage = nullptr;
			this->gTotalProgress->Controls->Add(this->pTotal);
			this->gTotalProgress->Font = nullptr;
			this->gTotalProgress->Name = L"gTotalProgress";
			this->gTotalProgress->TabStop = false;
			// 
			// pTotal
			// 
			this->pTotal->AccessibleDescription = nullptr;
			this->pTotal->AccessibleName = nullptr;
			resources->ApplyResources(this->pTotal, L"pTotal");
			this->pTotal->BackgroundImage = nullptr;
			this->pTotal->Font = nullptr;
			this->pTotal->Name = L"pTotal";
			// 
			// gStatistics
			// 
			this->gStatistics->AccessibleDescription = nullptr;
			this->gStatistics->AccessibleName = nullptr;
			resources->ApplyResources(this->gStatistics, L"gStatistics");
			this->gStatistics->BackgroundImage = nullptr;
			this->gStatistics->Controls->Add(this->lRemaining);
			this->gStatistics->Controls->Add(this->lTime);
			this->gStatistics->Controls->Add(this->lRatio);
			this->gStatistics->Controls->Add(this->lProjected);
			this->gStatistics->Controls->Add(this->lBefore);
			this->gStatistics->Controls->Add(this->label5);
			this->gStatistics->Controls->Add(this->label4);
			this->gStatistics->Controls->Add(this->label3);
			this->gStatistics->Controls->Add(this->lProjectedDesc);
			this->gStatistics->Controls->Add(this->label1);
			this->gStatistics->Font = nullptr;
			this->gStatistics->Name = L"gStatistics";
			this->gStatistics->TabStop = false;
			// 
			// lRemaining
			// 
			this->lRemaining->AccessibleDescription = nullptr;
			this->lRemaining->AccessibleName = nullptr;
			resources->ApplyResources(this->lRemaining, L"lRemaining");
			this->lRemaining->Font = nullptr;
			this->lRemaining->Name = L"lRemaining";
			// 
			// lTime
			// 
			this->lTime->AccessibleDescription = nullptr;
			this->lTime->AccessibleName = nullptr;
			resources->ApplyResources(this->lTime, L"lTime");
			this->lTime->Font = nullptr;
			this->lTime->Name = L"lTime";
			// 
			// lRatio
			// 
			this->lRatio->AccessibleDescription = nullptr;
			this->lRatio->AccessibleName = nullptr;
			resources->ApplyResources(this->lRatio, L"lRatio");
			this->lRatio->Font = nullptr;
			this->lRatio->Name = L"lRatio";
			// 
			// lProjected
			// 
			this->lProjected->AccessibleDescription = nullptr;
			this->lProjected->AccessibleName = nullptr;
			resources->ApplyResources(this->lProjected, L"lProjected");
			this->lProjected->Font = nullptr;
			this->lProjected->Name = L"lProjected";
			// 
			// lBefore
			// 
			this->lBefore->AccessibleDescription = nullptr;
			this->lBefore->AccessibleName = nullptr;
			resources->ApplyResources(this->lBefore, L"lBefore");
			this->lBefore->Font = nullptr;
			this->lBefore->Name = L"lBefore";
			// 
			// label5
			// 
			this->label5->AccessibleDescription = nullptr;
			this->label5->AccessibleName = nullptr;
			resources->ApplyResources(this->label5, L"label5");
			this->label5->Font = nullptr;
			this->label5->Name = L"label5";
			// 
			// label4
			// 
			this->label4->AccessibleDescription = nullptr;
			this->label4->AccessibleName = nullptr;
			resources->ApplyResources(this->label4, L"label4");
			this->label4->Font = nullptr;
			this->label4->Name = L"label4";
			// 
			// label3
			// 
			this->label3->AccessibleDescription = nullptr;
			this->label3->AccessibleName = nullptr;
			resources->ApplyResources(this->label3, L"label3");
			this->label3->Font = nullptr;
			this->label3->Name = L"label3";
			// 
			// lProjectedDesc
			// 
			this->lProjectedDesc->AccessibleDescription = nullptr;
			this->lProjectedDesc->AccessibleName = nullptr;
			resources->ApplyResources(this->lProjectedDesc, L"lProjectedDesc");
			this->lProjectedDesc->Font = nullptr;
			this->lProjectedDesc->Name = L"lProjectedDesc";
			// 
			// label1
			// 
			this->label1->AccessibleDescription = nullptr;
			this->label1->AccessibleName = nullptr;
			resources->ApplyResources(this->label1, L"label1");
			this->label1->Font = nullptr;
			this->label1->Name = L"label1";
			// 
			// label6
			// 
			this->label6->AccessibleDescription = nullptr;
			this->label6->AccessibleName = nullptr;
			resources->ApplyResources(this->label6, L"label6");
			this->label6->Font = nullptr;
			this->label6->Name = L"label6";
			// 
			// cPriority
			// 
			this->cPriority->AccessibleDescription = nullptr;
			this->cPriority->AccessibleName = nullptr;
			resources->ApplyResources(this->cPriority, L"cPriority");
			this->cPriority->BackgroundImage = nullptr;
			this->cPriority->DropDownStyle = System::Windows::Forms::ComboBoxStyle::DropDownList;
			this->cPriority->Font = nullptr;
			this->cPriority->FormattingEnabled = true;
			this->cPriority->Items->AddRange(gcnew cli::array< System::Object^  >(5) {resources->GetString(L"cPriority.Items"), resources->GetString(L"cPriority.Items1"), 
				resources->GetString(L"cPriority.Items2"), resources->GetString(L"cPriority.Items3"), resources->GetString(L"cPriority.Items4")});
			this->cPriority->Name = L"cPriority";
			this->cPriority->SelectedIndexChanged += gcnew System::EventHandler(this, &Form1::cPriority_SelectedIndexChanged);
			// 
			// cShutdown
			// 
			this->cShutdown->AccessibleDescription = nullptr;
			this->cShutdown->AccessibleName = nullptr;
			resources->ApplyResources(this->cShutdown, L"cShutdown");
			this->cShutdown->BackgroundImage = nullptr;
			this->cShutdown->Font = nullptr;
			this->cShutdown->Name = L"cShutdown";
			this->cShutdown->UseVisualStyleBackColor = true;
			// 
			// bCancel
			// 
			this->bCancel->AccessibleDescription = nullptr;
			this->bCancel->AccessibleName = nullptr;
			resources->ApplyResources(this->bCancel, L"bCancel");
			this->bCancel->BackgroundImage = nullptr;
			this->bCancel->DialogResult = System::Windows::Forms::DialogResult::Cancel;
			this->bCancel->Font = nullptr;
			this->bCancel->Name = L"bCancel";
			this->bCancel->UseVisualStyleBackColor = true;
			this->bCancel->Click += gcnew System::EventHandler(this, &Form1::bCancel_Click);
			// 
			// pThis
			// 
			this->pThis->StartInfo->Domain = L"";
			this->pThis->StartInfo->LoadUserProfile = false;
			this->pThis->StartInfo->Password = nullptr;
			this->pThis->StartInfo->StandardErrorEncoding = nullptr;
			this->pThis->StartInfo->StandardOutputEncoding = nullptr;
			this->pThis->StartInfo->UserName = L"";
			this->pThis->SynchronizingObject = this;
			// 
			// iTray
			// 
			this->iTray->BalloonTipIcon = System::Windows::Forms::ToolTipIcon::Info;
			resources->ApplyResources(this->iTray, L"iTray");
			this->iTray->Icon = nullptr;
			this->iTray->MouseMove += gcnew System::Windows::Forms::MouseEventHandler(this, &Form1::iTray_MouseMove);
			this->iTray->MouseDoubleClick += gcnew System::Windows::Forms::MouseEventHandler(this, &Form1::iTray_MouseDoubleClick);
			// 
			// iTrayList
			// 
			this->iTrayList->ImageStream = (cli::safe_cast<System::Windows::Forms::ImageListStreamer^  >(resources->GetObject(L"iTrayList.ImageStream")));
			this->iTrayList->TransparentColor = System::Drawing::Color::Transparent;
			this->iTrayList->Images->SetKeyName(0, L"tray1.ico");
			this->iTrayList->Images->SetKeyName(1, L"tray2.ico");
			this->iTrayList->Images->SetKeyName(2, L"tray3.ico");
			this->iTrayList->Images->SetKeyName(3, L"tray4.ico");
			this->iTrayList->Images->SetKeyName(4, L"tray5.ico");
			this->iTrayList->Images->SetKeyName(5, L"tray6.ico");
			// 
			// Form1
			// 
			this->AccessibleDescription = nullptr;
			this->AccessibleName = nullptr;
			resources->ApplyResources(this, L"$this");
			this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::Font;
			this->BackgroundImage = nullptr;
			this->CancelButton = this->bCancel;
			this->Controls->Add(this->bCancel);
			this->Controls->Add(this->cShutdown);
			this->Controls->Add(this->cPriority);
			this->Controls->Add(this->label6);
			this->Controls->Add(this->gStatistics);
			this->Controls->Add(this->gTotalProgress);
			this->Controls->Add(this->gCurrentProgress);
			this->Controls->Add(this->gFilename);
			this->Font = nullptr;
			this->FormBorderStyle = System::Windows::Forms::FormBorderStyle::FixedSingle;
			this->Icon = nullptr;
			this->MaximizeBox = false;
			this->Name = L"Form1";
			this->LocationChanged += gcnew System::EventHandler(this, &Form1::Form1_LocationChanged);
			this->Load += gcnew System::EventHandler(this, &Form1::Form1_Load);
			this->gFilename->ResumeLayout(false);
			this->gCurrentProgress->ResumeLayout(false);
			this->gTotalProgress->ResumeLayout(false);
			this->gStatistics->ResumeLayout(false);
			this->gStatistics->PerformLayout();
			this->ResumeLayout(false);
			this->PerformLayout();

		}
#pragma endregion
	//modern layout: a column of cards (file, progress bars, statistics as a two column grid) and a bottom row (priority, cancel, shutdown)
	private: System::Windows::Forms::TableLayoutPanel ^statsTable;
	private: System::Void onDpiChanged(System::Object^ sender, System::Windows::Forms::DpiChangedEventArgs^ e){
				 //(positions are computed from DeviceDpi: also valid after the window moved to another monitor; deferred, so that the fonts are scaled already)
				 this->BeginInvoke(gcnew System::Windows::Forms::MethodInvoker(this, &Form1::buildLayout));
			 }
	private: System::Void buildLayout(){
				 float k = this->DeviceDpi / 96.0f;
				 if(statsTable == nullptr)
					 this->DpiChanged += gcnew System::Windows::Forms::DpiChangedEventHandler(this, &Form1::onDpiChanged);
				 this->SuspendLayout();
				 this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::None;
				 this->ClientSize = System::Drawing::Size((int)(420 * k), (int)(452 * k));
				 int m = (int)(16 * k), w = (int)(388 * k), cw = w - (int)(24 * k);
				 gFilename->SetBounds(m, m, w, (int)(54 * k));
				 lFilename->SetBounds((int)(12 * k), (int)(26 * k), cw, (int)(20 * k));
				 gCurrentProgress->SetBounds(m, (int)(80 * k), w, (int)(58 * k));
				 pCurrent->SetBounds((int)(12 * k), (int)(30 * k), cw, (int)(16 * k));
				 gTotalProgress->SetBounds(m, (int)(148 * k), w, (int)(58 * k));
				 pTotal->SetBounds((int)(12 * k), (int)(30 * k), cw, (int)(16 * k));
				 gStatistics->SetBounds(m, (int)(216 * k), w, (int)(154 * k));

				 //statistics: label | value, values right aligned
				 System::Windows::Forms::TableLayoutPanel ^t = statsTable;
				 bool first = (t == nullptr);
				 if(first) t = gcnew System::Windows::Forms::TableLayoutPanel();
				 statsTable = t;
				 t->SetBounds((int)(12 * k), (int)(28 * k), cw, (int)(118 * k));
				 if(first){
					 t->ColumnCount = 2;
					 t->RowCount = 5;
					 t->ColumnStyles->Add(gcnew System::Windows::Forms::ColumnStyle(System::Windows::Forms::SizeType::Percent, 62.0f));
					 t->ColumnStyles->Add(gcnew System::Windows::Forms::ColumnStyle(System::Windows::Forms::SizeType::Percent, 38.0f));
					 for(int r = 0; r < 5; ++r)
						 t->RowStyles->Add(gcnew System::Windows::Forms::RowStyle(System::Windows::Forms::SizeType::Percent, 20.0f));
				 }
				 cli::array<System::Windows::Forms::Label^> ^names = gcnew cli::array<System::Windows::Forms::Label^>{label1, lProjectedDesc, label3, label4, label5};
				 cli::array<System::Windows::Forms::Label^> ^vals = gcnew cli::array<System::Windows::Forms::Label^>{lBefore, lProjected, lRatio, lTime, lRemaining};
				 for(int r = 0; r < 5; ++r){
					 if(first){
						 gStatistics->Controls->Remove(names[r]);
						 gStatistics->Controls->Remove(vals[r]);
						 names[r]->AutoSize = false; names[r]->Dock = System::Windows::Forms::DockStyle::Fill;
						 names[r]->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
						 names[r]->Margin = System::Windows::Forms::Padding(0);
						 vals[r]->AutoSize = false; vals[r]->Dock = System::Windows::Forms::DockStyle::Fill;
						 vals[r]->TextAlign = System::Drawing::ContentAlignment::MiddleRight;
						 vals[r]->Margin = System::Windows::Forms::Padding(0);
						 t->Controls->Add(names[r], 0, r);
						 t->Controls->Add(vals[r], 1, r);
					 }
					 //(WinForms does not scale fonts with AutoScaleMode None: the values take the size of the form font)
					 vals[r]->Font = gcnew System::Drawing::Font(L"Segoe UI Semibold", this->Font->Size);
				 }
				 if(first) gStatistics->Controls->Add(t);

				 //bottom row
				 label6->AutoSize = true;
				 label6->Location = System::Drawing::Point(m, (int)(390 * k));
				 cPriority->SetBounds(m + (int)(60 * k), (int)(386 * k), (int)(150 * k), (int)(28 * k));
				 bCancel->SetBounds(m + w - (int)(100 * k), (int)(384 * k), (int)(100 * k), (int)(32 * k));
				 cShutdown->Anchor = (System::Windows::Forms::AnchorStyles)(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
				 cShutdown->AutoSize = true;
				 cShutdown->Location = System::Drawing::Point(m, (int)(422 * k));
				 this->ResumeLayout(false);
				 this->PerformLayout();
			 }
	//screenshot harness: fills the window with the numbers of a compression in progress
	public: System::Void shotSample(bool started){
				 lFilename->Text = L"Pictures/Holiday 2026/IMG_20261103_182005.jpg";
				 pCurrent->Value = started ? 64 : 0;
				 pTotal->Value = started ? 37 : 0;
				 lBefore->Text = L"256.4MB";
				 lProjectedDesc->Text = L"Archive size:";
				 lProjected->Text = started ? L"61.8MB" : L"?";
				 lRatio->Text = started ? L"24.1%" : L"?";
				 lTime->Text = started ? L"00:02:41" : L"00:00:00";
				 lRemaining->Text = started ? L"00:04:35" : L"--:--:--";
				 this->Text = started ? L"37.4% compressing..." : L"KGB Archiver 2";
				 pThis = Diagnostics::Process::GetCurrentProcess();
				 cPriority->SelectedIndex = 2;
			 }
	private: clock_t BalloonTipTime;
	private: System::Void Form1_Load(System::Object^  sender, System::EventArgs^  e) {
				 this->DialogResult = System::Windows::Forms::DialogResult::Cancel;

				 pThis = Diagnostics::Process::GetCurrentProcess();
				 pThis->PriorityBoostEnabled = true;
				 cPriority->SelectedIndex = 2;
				 BalloonTipTime = clock();
				 iTray->Visible = !KgbUi::Pal::Offscreen;   //(test hook: no tray icon / balloons off-screen)

				 loaded = true;
			 }
private: System::Void cPriority_SelectedIndexChanged(System::Object^  sender, System::EventArgs^  e) {
			 switch(cPriority->SelectedIndex){
				case 0: pThis->PriorityClass = Diagnostics::ProcessPriorityClass::High; break;
				case 1: pThis->PriorityClass = Diagnostics::ProcessPriorityClass::AboveNormal; break;
				case 2: pThis->PriorityClass = Diagnostics::ProcessPriorityClass::Normal; break;
				case 3: pThis->PriorityClass = Diagnostics::ProcessPriorityClass::BelowNormal; break;
				case 4: pThis->PriorityClass = Diagnostics::ProcessPriorityClass::Idle; break;
			 }
		 }
private: System::Void iTray_MouseMove(System::Object^  sender, System::Windows::Forms::MouseEventArgs^  e) {
			 if(clock()-BalloonTipTime > 1000){
				 if(!KgbUi::Pal::Offscreen) iTray->ShowBalloonTip(1000);
				 BalloonTipTime = clock();
			 }
		 }
//minimizing leaves the window on the taskbar; only the "run in background" mode (-b) hides it to the tray
public: bool hideToTray;
public: System::Void Form1_LocationChanged(System::Object^  sender, System::EventArgs^  e) {
			 if(hideToTray && this->WindowState == FormWindowState::Minimized){
				 //this->DialogResult = System::Windows::Forms::DialogResult::None;
				 //this->WindowState = FormWindowState::Normal;
				 this->Visible = false;
				 
			 }
		 }
private: System::Void iTray_MouseDoubleClick(System::Object^  sender, System::Windows::Forms::MouseEventArgs^  e) {
			 this->Visible = true;
			 this->WindowState = FormWindowState::Normal;
			 //this->ShowInTaskbar = true;
		 }
private: System::Void bCancel_Click(System::Object^  sender, System::EventArgs^  e) {
			 this->loaded = false;
			 this->DialogResult = System::Windows::Forms::DialogResult::Cancel;
			 this->Close();
		 }
};
}

