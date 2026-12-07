#pragma once

using namespace System;
using namespace System::ComponentModel;
using namespace System::Collections;
using namespace System::Windows::Forms;
using namespace System::Data;
using namespace System::Drawing;


namespace KGBArchiver2net {

	/// <summary>
	/// Summary for About
	///
	/// WARNING: If you change the name of this class, you will need to change the
	///          'Resource File Name' property for the managed resource compiler tool
	///          associated with all .resx files this class depends on.  Otherwise,
	///          the designers will not be able to interact properly with localized
	///          resources associated with this form.
	/// </summary>
	public ref class About : public System::Windows::Forms::Form
	{
	public:
		About(void)
		{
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
		~About()
		{
			if (components)
			{
				delete components;
			}
		}
	private: System::Windows::Forms::Label^  lVer;
	private: System::Windows::Forms::TabControl^  tabControl1;
	private: System::Windows::Forms::TabPage^  tDonations;
	private: System::Windows::Forms::TextBox^  tCredits;
	private: System::Windows::Forms::PictureBox^  pLogo;
	private: System::Windows::Forms::Label^  lEdition;
	private: System::Windows::Forms::Label^  lInfo;
	private: System::Windows::Forms::TabPage^  tLicense;
	private: System::Windows::Forms::LinkLabel^  lHomepage;
	private: System::Windows::Forms::LinkLabel^  lOriginal;
	private: System::Windows::Forms::Button^  bOk;
	private: System::Windows::Forms::TextBox^  textBox1;


	protected: 

	protected: 

	private:
		/// <summary>
		/// Required designer variable.
		/// </summary>
		System::ComponentModel::Container ^components;

#pragma region Windows Form Designer generated code
		/// <summary>
		/// Required method for Designer support - do not modify
		/// the contents of this method with the code editor.
		/// </summary>
		void InitializeComponent(void)
		{
			System::ComponentModel::ComponentResourceManager^  resources = (gcnew System::ComponentModel::ComponentResourceManager(About::typeid));
			this->lVer = (gcnew System::Windows::Forms::Label());
			this->tabControl1 = (gcnew KgbUi::KTabControl());
			this->tDonations = (gcnew System::Windows::Forms::TabPage());
			this->tCredits = (gcnew System::Windows::Forms::TextBox());
			this->pLogo = (gcnew System::Windows::Forms::PictureBox());
			this->lEdition = (gcnew System::Windows::Forms::Label());
			this->lInfo = (gcnew System::Windows::Forms::Label());
			this->tLicense = (gcnew System::Windows::Forms::TabPage());
			this->textBox1 = (gcnew System::Windows::Forms::TextBox());
			this->lHomepage = (gcnew System::Windows::Forms::LinkLabel());
			this->bOk = (gcnew System::Windows::Forms::Button());
			this->tabControl1->SuspendLayout();
			this->tDonations->SuspendLayout();
			this->tLicense->SuspendLayout();
			this->SuspendLayout();
			// 
			// lVer
			// 
			this->lVer->AccessibleDescription = nullptr;
			this->lVer->AccessibleName = nullptr;
			resources->ApplyResources(this->lVer, L"lVer");
			this->lVer->Font = nullptr;
			this->lVer->Name = L"lVer";
			// 
			// tabControl1
			// 
			this->tabControl1->AccessibleDescription = nullptr;
			this->tabControl1->AccessibleName = nullptr;
			resources->ApplyResources(this->tabControl1, L"tabControl1");
			this->tabControl1->BackgroundImage = nullptr;
			this->tabControl1->Controls->Add(this->tDonations);
			this->tabControl1->Controls->Add(this->tLicense);
			this->tabControl1->Font = nullptr;
			this->tabControl1->Name = L"tabControl1";
			this->tabControl1->SelectedIndex = 0;
			// 
			// tDonations
			// 
			this->tDonations->AccessibleDescription = nullptr;
			this->tDonations->AccessibleName = nullptr;
			resources->ApplyResources(this->tDonations, L"tDonations");
			this->tDonations->BackgroundImage = nullptr;
			this->tDonations->Controls->Add(this->tCredits);
			this->tDonations->Font = nullptr;
			this->tDonations->Name = L"tDonations";
			this->tDonations->UseVisualStyleBackColor = true;
			// 
			// tCredits
			// 
			this->tCredits->Name = L"tCredits";
			this->tCredits->Multiline = true;
			this->tCredits->ReadOnly = true;
			this->tCredits->ScrollBars = System::Windows::Forms::ScrollBars::Vertical;
			this->tCredits->BorderStyle = System::Windows::Forms::BorderStyle::None;
			this->tCredits->Dock = System::Windows::Forms::DockStyle::Fill;
			// 
			// pLogo
			// 
			this->pLogo->Name = L"pLogo";
			this->pLogo->SizeMode = System::Windows::Forms::PictureBoxSizeMode::Zoom;
			// 
			// lEdition
			// 
			this->lEdition->Name = L"lEdition";
			this->lEdition->AutoSize = true;
			// 
			// lInfo
			// 
			this->lInfo->Name = L"lInfo";
			this->lInfo->AutoSize = true;
			// 
			// tLicense
			// 
			this->tLicense->AccessibleDescription = nullptr;
			this->tLicense->AccessibleName = nullptr;
			resources->ApplyResources(this->tLicense, L"tLicense");
			this->tLicense->BackgroundImage = nullptr;
			this->tLicense->Controls->Add(this->textBox1);
			this->tLicense->Font = nullptr;
			this->tLicense->Name = L"tLicense";
			this->tLicense->UseVisualStyleBackColor = true;
			// 
			// textBox1
			// 
			this->textBox1->AccessibleDescription = nullptr;
			this->textBox1->AccessibleName = nullptr;
			resources->ApplyResources(this->textBox1, L"textBox1");
			this->textBox1->BackColor = System::Drawing::SystemColors::Window;
			this->textBox1->BackgroundImage = nullptr;
			this->textBox1->Font = nullptr;
			this->textBox1->Name = L"textBox1";
			this->textBox1->ReadOnly = true;
			// 
			// lHomepage
			// 
			this->lHomepage->AccessibleDescription = nullptr;
			this->lHomepage->AccessibleName = nullptr;
			resources->ApplyResources(this->lHomepage, L"lHomepage");
			this->lHomepage->Font = nullptr;
			this->lHomepage->Name = L"lHomepage";
			this->lHomepage->TabStop = true;
			this->lHomepage->LinkClicked += gcnew System::Windows::Forms::LinkLabelLinkClickedEventHandler(this, &About::lHomepage_LinkClicked);
			// 
			// bOk
			// 
			this->bOk->AccessibleDescription = nullptr;
			this->bOk->AccessibleName = nullptr;
			resources->ApplyResources(this->bOk, L"bOk");
			this->bOk->BackgroundImage = nullptr;
			this->bOk->DialogResult = System::Windows::Forms::DialogResult::OK;
			this->bOk->Font = nullptr;
			this->bOk->Name = L"bOk";
			this->bOk->UseVisualStyleBackColor = true;
			// 
			// About
			// 
			this->AccessibleDescription = nullptr;
			this->AccessibleName = nullptr;
			resources->ApplyResources(this, L"$this");
			this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::Font;
			this->BackgroundImage = nullptr;
			this->Controls->Add(this->pLogo);
			this->Controls->Add(this->lEdition);
			this->Controls->Add(this->lInfo);
			this->Controls->Add(this->bOk);
			this->Controls->Add(this->lHomepage);
			this->Controls->Add(this->tabControl1);
			this->Controls->Add(this->lVer);
			this->Font = nullptr;
			this->FormBorderStyle = System::Windows::Forms::FormBorderStyle::FixedDialog;
			this->Icon = nullptr;
			this->MaximizeBox = false;
			this->MinimizeBox = false;
			this->Name = L"About";
			this->Load += gcnew System::EventHandler(this, &About::About_Load);
			this->tabControl1->ResumeLayout(false);
			this->tDonations->ResumeLayout(false);
			this->tLicense->ResumeLayout(false);
			this->tLicense->PerformLayout();
			this->ResumeLayout(false);
			this->PerformLayout();

		}
#pragma endregion
	//modern layout: header with the logo, version and credits, tabs with credits and license, link and OK at the bottom
	private: System::Void buildLayout(){
				 float k = this->DeviceDpi / 96.0f;
				 this->SuspendLayout();
				 this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::None;
				 this->ClientSize = System::Drawing::Size((int)(560 * k), (int)(540 * k));
				 pLogo->SetBounds((int)(24 * k), (int)(22 * k), (int)(56 * k), (int)(56 * k));
				 lVer->Font = gcnew System::Drawing::Font(L"Segoe UI Semibold", 16.0f);
				 lVer->Text = L"KGB Archiver 2.2";
				 lVer->Location = System::Drawing::Point((int)(94 * k), (int)(18 * k));
				 lEdition->Text = getString("AboutEdition");
				 lEdition->Font = gcnew System::Drawing::Font(L"Segoe UI", 10.0f);
				 lEdition->Location = System::Drawing::Point((int)(96 * k), (int)(54 * k));
				 lInfo->Text = getString("AboutAuthor") + L"  |  \u00A9 2005-2007\r\n" + getString("AboutLicense") + L"\r\n" + String::Format(getString("BuildDate"), gcnew String(__DATE__) + L" " + gcnew String(__TIME__));
				 lInfo->Location = System::Drawing::Point((int)(96 * k), (int)(80 * k));
				 tabControl1->SetBounds((int)(20 * k), (int)(142 * k), (int)(520 * k), (int)(310 * k));
				 tabControl1->Anchor = (System::Windows::Forms::AnchorStyles)(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
				 tabControl1->Padding = System::Drawing::Point((int)(14 * k), (int)(6 * k));
				 tDonations->Text = getString("Credits");
				 tCredits->Text = getString("AboutCredits")->Replace(L"\r\n", L"\n")->Replace(L"\n", L"\r\n");
				 tCredits->Select(0, 0);
				 //the project page and the original project (SourceForge); the link is the URL part of the text
				 if(lOriginal == nullptr){
					 lOriginal = gcnew System::Windows::Forms::LinkLabel();
					 lOriginal->Name = L"lOriginal";
					 lOriginal->TabStop = true;
					 this->Controls->Add(lOriginal);
					 lOriginal->LinkClicked += gcnew System::Windows::Forms::LinkLabelLinkClickedEventHandler(this, &About::lHomepage_LinkClicked);
				 }
				 setLink(lHomepage, getString("AboutProjectPage"), L"https://github.com/awatarpc123/kgb-archiver-modernized");
				 setLink(lOriginal, getString("AboutOriginalPage"), L"https://sourceforge.net/projects/kgbarchiver/");
				 lHomepage->AutoSize = true; lOriginal->AutoSize = true;
				 lHomepage->Location = System::Drawing::Point((int)(22 * k), (int)(464 * k));
				 lOriginal->Location = System::Drawing::Point((int)(22 * k), (int)(490 * k));
				 bOk->Size = System::Drawing::Size((int)(90 * k), (int)(30 * k));
				 bOk->Location = System::Drawing::Point((int)(450 * k), (int)(490 * k));
				 this->ResumeLayout(false);
				 this->PerformLayout();
			 }
	private: System::Void About_Load(System::Object^  sender, System::EventArgs^  e) {
				 try{
					 pLogo->Image = (gcnew System::Drawing::Icon(this->Icon, 64, 64))->ToBitmap();
				 }catch(Exception ^){}
			 }
	private: System::Void setLink(System::Windows::Forms::LinkLabel ^l, String ^format, String ^url){
				 int pos = format->IndexOf(L"{0}");
				 l->Text = String::Format(format, url);
				 l->Links->Clear();
				 l->Links->Add(pos < 0 ? 0 : pos, url->Length, url);
			 }
	private: System::Void lHomepage_LinkClicked(System::Object^  sender, System::Windows::Forms::LinkLabelLinkClickedEventArgs^  e) {
				 String ^url = dynamic_cast<String^>(e->Link->LinkData);
				 if(url != nullptr && url->StartsWith(L"https://")){
					 Diagnostics::ProcessStartInfo ^u = gcnew Diagnostics::ProcessStartInfo(url); u->UseShellExecute = true; Diagnostics::Process::Start(u);
				 }
			 }
};
}
