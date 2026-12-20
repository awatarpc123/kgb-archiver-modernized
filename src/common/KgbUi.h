// KgbUi.h - modern look for the WinForms front ends (shared by "KGB Archiver 2 .net" and kgb2compressor).
//
//  * light / dark theme that follows Windows (Application::SetColorMode) plus an explicit choice
//    (System / Light / Dark, stored in HKCU\Software\KGB Archiver 2\skin by the main application);
//    the environment variable KGB_THEME=light|dark wins over everything (used for screenshots),
//  * Segoe UI 9pt, flat controls, owner drawn group boxes / tabs / progress bars,
//  * a ToolStrip renderer for both themes,
//  * icons drawn at run time from the "Segoe Fluent Icons" font (fallback "Segoe MDL2 Assets"),
//  * DwmSetWindowAttribute (dark title bar, caption colour) and SetWindowTheme (DarkMode_Explorer / CFD) for the native controls
//    that WinForms does not theme in dark mode by itself.
//
// Everything is header only; the header is included by exactly one translation unit of each project.
#pragma once

#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "user32.lib")

namespace KgbUi {

	using namespace System;
	using namespace System::Collections::Generic;
	using namespace System::ComponentModel;
	using namespace System::Drawing;
	using namespace System::Drawing::Drawing2D;
	using namespace System::Drawing::Imaging;
	using namespace System::Drawing::Text;
	using namespace System::Windows::Forms;
	using System::Drawing::Rectangle;   //(the GDI function Rectangle of windows.h would be ambiguous)

	//------------------------------------------------------------------------------------------------------------------
	// palette
	//------------------------------------------------------------------------------------------------------------------
	public ref class Pal abstract sealed {
	public:
		static bool Dark = false;
		static int Dpi = 96;
		static Color Bg, Card, Content, Input, Fg, Muted, Disabled, Border, Divider, Hover, Pressed, Accent, AccentText, Link, Selected;
		static String ^IconFont = nullptr;      //"Segoe Fluent Icons" or "Segoe MDL2 Assets"

		//TEST HOOK ONLY: KGB_OFFSCREEN=1 (also set by the screenshot harness) keeps every window of the process off the visible
		//screen and away from the focus (parked far outside the virtual screen, WS_EX_NOACTIVATE, no taskbar button), turns off
		//the tray icon balloons, writes nothing to the registry on exit and shows message boxes on stderr instead.
		//Real users never set it, so the normal behaviour is unchanged.
		static bool Offscreen = (Environment::GetEnvironmentVariable(L"KGB_OFFSCREEN") == L"1");
		static void Box(String ^text, String ^caption){
			if(Offscreen)
				Console::Error->WriteLine(caption + L": " + text);
			else
				MessageBox::Show(text, caption);
		}
		static void Box(String ^text){ Box(text, L""); }

		//a warning the user may override; "No" is the default, off-screen the answer is always "No"
		static bool Ask(String ^text, String ^caption){
			if(Offscreen){
				Console::Error->WriteLine(caption + L": " + text);
				return false;
			}
			return MessageBox::Show(text, caption, MessageBoxButtons::YesNo, MessageBoxIcon::Warning,
				MessageBoxDefaultButton::Button2) == DialogResult::Yes;
		}

		static int S(int v){ return (int)Math::Round(v * Dpi / 96.0); }
		static COLORREF Ref(Color c){ return RGB(c.R, c.G, c.B); }
	};

	static Color Rgb(int r, int g, int b){ return Color::FromArgb(255, r, g, b); }

	//rounded rectangle path
	static GraphicsPath ^RoundRect(RectangleF r, float radius){
		GraphicsPath ^p = gcnew GraphicsPath();
		float d = radius * 2.0f;
		if(d > r.Width) d = r.Width;
		if(d > r.Height) d = r.Height;
		if(d < 1.0f){ p->AddRectangle(r); return p; }
		p->AddArc(r.X, r.Y, d, d, 180, 90);
		p->AddArc(r.Right - d, r.Y, d, d, 270, 90);
		p->AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
		p->AddArc(r.X, r.Bottom - d, d, d, 90, 90);
		p->CloseFigure();
		return p;
	}

	//------------------------------------------------------------------------------------------------------------------
	// glyphs of the icon font
	//------------------------------------------------------------------------------------------------------------------
	public ref class Glyph abstract sealed {
	private:
		static Dictionary<String^, Bitmap^> ^cache = gcnew Dictionary<String^, Bitmap^>();
	public:
		static void ClearCache(){
			for each(KeyValuePair<String^, Bitmap^> kv in cache)
				delete kv.Value;
			cache->Clear();
		}

		static String ^FamilyName(){
			if(Pal::IconFont == nullptr){
				String ^found = nullptr;
				try{
					InstalledFontCollection ^fc = gcnew InstalledFontCollection();
					for each(FontFamily ^f in fc->Families){
						if(f->Name == L"Segoe Fluent Icons"){ found = f->Name; break; }
						if(f->Name == L"Segoe MDL2 Assets" && found == nullptr) found = f->Name;
					}
				}catch(Exception ^){}
				Pal::IconFont = (found != nullptr ? found : L"Segoe UI Symbol");
			}
			return Pal::IconFont;
		}

		//a square bitmap (px x px, premultiplied alpha) with one glyph in the given colour
		static Bitmap ^Render(int codepoint, int px, Color c){
			String ^key = codepoint.ToString() + L"/" + px.ToString() + L"/" + c.ToArgb().ToString();
			Bitmap ^b;
			if(cache->TryGetValue(key, b))
				return b;
			b = gcnew Bitmap(px, px, PixelFormat::Format32bppPArgb);
			Graphics ^g = Graphics::FromImage(b);
			g->TextRenderingHint = TextRenderingHint::AntiAliasGridFit;
			g->SmoothingMode = SmoothingMode::AntiAlias;
			g->CompositingQuality = CompositingQuality::HighQuality;
			System::Drawing::Font ^f = gcnew System::Drawing::Font(FamilyName(), (float)px * 0.92f, FontStyle::Regular, GraphicsUnit::Pixel);
			StringFormat ^sf = gcnew StringFormat(StringFormat::GenericTypographic);
			sf->Alignment = StringAlignment::Center;
			sf->LineAlignment = StringAlignment::Center;
			sf->FormatFlags = sf->FormatFlags | StringFormatFlags::NoWrap | StringFormatFlags::NoClip;
			SolidBrush ^br = gcnew SolidBrush(c);
			g->DrawString(gcnew String((wchar_t)codepoint, 1), f, br, RectangleF(0.0f, 0.0f, (float)px, (float)px + 1.0f), sf);
			delete br; delete sf; delete f; delete g;
			cache[key] = b;
			return b;
		}
	};

	//------------------------------------------------------------------------------------------------------------------
	// ToolStrip renderer
	//------------------------------------------------------------------------------------------------------------------
	public ref class KColorTable : public ProfessionalColorTable {
	public:
		KColorTable(){ UseSystemColors = false; }
		property Color ToolStripDropDownBackground { virtual Color get() override { return Pal::Card; } }
		property Color ImageMarginGradientBegin { virtual Color get() override { return Pal::Card; } }
		property Color ImageMarginGradientMiddle { virtual Color get() override { return Pal::Card; } }
		property Color ImageMarginGradientEnd { virtual Color get() override { return Pal::Card; } }
		property Color MenuBorder { virtual Color get() override { return Pal::Border; } }
		property Color MenuItemBorder { virtual Color get() override { return Pal::Hover; } }
		property Color MenuItemSelected { virtual Color get() override { return Pal::Hover; } }
		property Color MenuStripGradientBegin { virtual Color get() override { return Pal::Bg; } }
		property Color MenuStripGradientEnd { virtual Color get() override { return Pal::Bg; } }
		property Color ToolStripGradientBegin { virtual Color get() override { return Pal::Bg; } }
		property Color ToolStripGradientMiddle { virtual Color get() override { return Pal::Bg; } }
		property Color ToolStripGradientEnd { virtual Color get() override { return Pal::Bg; } }
		property Color ToolStripBorder { virtual Color get() override { return Pal::Bg; } }
		property Color ToolStripPanelGradientBegin { virtual Color get() override { return Pal::Bg; } }
		property Color ToolStripPanelGradientEnd { virtual Color get() override { return Pal::Bg; } }
		property Color ToolStripContentPanelGradientBegin { virtual Color get() override { return Pal::Bg; } }
		property Color ToolStripContentPanelGradientEnd { virtual Color get() override { return Pal::Bg; } }
		property Color SeparatorDark { virtual Color get() override { return Pal::Divider; } }
		property Color SeparatorLight { virtual Color get() override { return Pal::Divider; } }
		property Color StatusStripGradientBegin { virtual Color get() override { return Pal::Bg; } }
		property Color StatusStripGradientEnd { virtual Color get() override { return Pal::Bg; } }
		property Color ButtonSelectedHighlight { virtual Color get() override { return Pal::Hover; } }
		property Color ButtonSelectedGradientBegin { virtual Color get() override { return Pal::Hover; } }
		property Color ButtonSelectedGradientMiddle { virtual Color get() override { return Pal::Hover; } }
		property Color ButtonSelectedGradientEnd { virtual Color get() override { return Pal::Hover; } }
		property Color ButtonPressedGradientBegin { virtual Color get() override { return Pal::Pressed; } }
		property Color ButtonPressedGradientMiddle { virtual Color get() override { return Pal::Pressed; } }
		property Color ButtonPressedGradientEnd { virtual Color get() override { return Pal::Pressed; } }
		property Color ButtonSelectedBorder { virtual Color get() override { return Pal::Hover; } }
		property Color ButtonPressedBorder { virtual Color get() override { return Pal::Pressed; } }
	};

	public ref class KRenderer : public ToolStripProfessionalRenderer {
	private:
		static void FillRound(Graphics ^g, Rectangle r, Color c, float radius){
			SmoothingMode old = g->SmoothingMode;
			g->SmoothingMode = SmoothingMode::AntiAlias;
			GraphicsPath ^p = RoundRect(RectangleF((float)r.X, (float)r.Y, (float)r.Width, (float)r.Height), radius);
			SolidBrush ^b = gcnew SolidBrush(c);
			g->FillPath(b, p);
			delete b; delete p;
			g->SmoothingMode = old;
		}
		static float Sc(Graphics ^g){ return g->DpiX / 96.0f; }
	public:
		KRenderer() : ToolStripProfessionalRenderer(gcnew KColorTable()){
			RoundedEdges = false;
		}

	protected:
		virtual void OnRenderToolStripBackground(ToolStripRenderEventArgs ^e) override {
			SolidBrush ^b = gcnew SolidBrush(dynamic_cast<ToolStripDropDown^>(e->ToolStrip) != nullptr ? Pal::Card : Pal::Bg);
			e->Graphics->FillRectangle(b, e->AffectedBounds);
			delete b;
		}
		virtual void OnRenderToolStripPanelBackground(ToolStripPanelRenderEventArgs ^e) override {
			SolidBrush ^b = gcnew SolidBrush(Pal::Bg);
			e->Graphics->FillRectangle(b, e->ToolStripPanel->ClientRectangle);
			delete b;
		}
		virtual void OnRenderToolStripContentPanelBackground(ToolStripContentPanelRenderEventArgs ^e) override {
			SolidBrush ^b = gcnew SolidBrush(Pal::Bg);
			e->Graphics->FillRectangle(b, e->ToolStripContentPanel->ClientRectangle);
			delete b;
		}
		virtual void OnRenderToolStripBorder(ToolStripRenderEventArgs ^e) override {
			ToolStripDropDown ^dd = dynamic_cast<ToolStripDropDown^>(e->ToolStrip);
			if(dd != nullptr){
				Pen ^p = gcnew Pen(Pal::Border);
				e->Graphics->DrawRectangle(p, 0, 0, dd->Width - 1, dd->Height - 1);
				delete p;
			}else if(dynamic_cast<StatusStrip^>(e->ToolStrip) != nullptr){
				Pen ^p = gcnew Pen(Pal::Divider);
				e->Graphics->DrawLine(p, 0, 0, e->ToolStrip->Width, 0);
				delete p;
			}
		}
		virtual void OnRenderImageMargin(ToolStripRenderEventArgs ^e) override { }

		virtual void OnRenderMenuItemBackground(ToolStripItemRenderEventArgs ^e) override {
			ToolStripItem ^item = e->Item;
			if(!item->Enabled || !(item->Selected || item->Pressed))
				return;
			float s = Sc(e->Graphics);
			Rectangle r(0, 0, item->Width, item->Height);
			r.Inflate((int)(-3 * s), (int)(-2 * s));
			if(!item->IsOnDropDown){
				r = Rectangle(0, 0, item->Width, item->Height);
				r.Inflate((int)(-1 * s), (int)(-2 * s));
			}
			FillRound(e->Graphics, r, (item->Pressed && !item->IsOnDropDown) ? Pal::Pressed : Pal::Hover, 4.0f * s);
		}
		void RenderButtonish(ToolStripItemRenderEventArgs ^e){
			ToolStripItem ^item = e->Item;
			ToolStripButton ^tb = dynamic_cast<ToolStripButton^>(item);
			bool checkd = (tb != nullptr && tb->Checked);
			if(!item->Enabled || !(item->Selected || item->Pressed || checkd))
				return;
			float s = Sc(e->Graphics);
			Rectangle r(0, 0, item->Width, item->Height);
			r.Inflate((int)(-1 * s), (int)(-1 * s));
			FillRound(e->Graphics, r, (item->Pressed || checkd) ? Pal::Pressed : Pal::Hover, 4.0f * s);
		}
		virtual void OnRenderButtonBackground(ToolStripItemRenderEventArgs ^e) override { RenderButtonish(e); }
		virtual void OnRenderDropDownButtonBackground(ToolStripItemRenderEventArgs ^e) override { RenderButtonish(e); }
		virtual void OnRenderOverflowButtonBackground(ToolStripItemRenderEventArgs ^e) override { RenderButtonish(e); }
		virtual void OnRenderSplitButtonBackground(ToolStripItemRenderEventArgs ^e) override { RenderButtonish(e); }
		virtual void OnRenderGrip(ToolStripGripRenderEventArgs ^e) override { }
		virtual void OnRenderStatusStripSizingGrip(ToolStripRenderEventArgs ^e) override { }

		virtual void OnRenderSeparator(ToolStripSeparatorRenderEventArgs ^e) override {
			ToolStripItem ^item = e->Item;
			float s = Sc(e->Graphics);
			Pen ^p = gcnew Pen(Pal::Divider);
			if(e->Vertical){
				int x = item->Width / 2;
				e->Graphics->DrawLine(p, x, (int)(4 * s), x, item->Height - (int)(4 * s));
			}else{
				int y = item->Height / 2;
				int m = item->IsOnDropDown ? 0 : (int)(4 * s);
				e->Graphics->DrawLine(p, m, y, item->Width - m, y);
			}
			delete p;
		}
		virtual void OnRenderArrow(ToolStripArrowRenderEventArgs ^e) override {
			Graphics ^g = e->Graphics;
			float s = Sc(g);
			Rectangle r = e->ArrowRectangle;
			float cx = r.X + r.Width / 2.0f, cy = r.Y + r.Height / 2.0f;
			float a = 2.5f * s;
			Pen ^p = gcnew Pen(e->Item->Enabled ? Pal::Muted : Pal::Disabled, Math::Max(1.0f, 1.2f * s));
			p->StartCap = LineCap::Round; p->EndCap = LineCap::Round;
			SmoothingMode old = g->SmoothingMode;
			g->SmoothingMode = SmoothingMode::AntiAlias;
			if(e->Direction == ArrowDirection::Right){
				g->DrawLines(p, gcnew array<PointF>{PointF(cx - a * 0.6f, cy - a), PointF(cx + a * 0.6f, cy), PointF(cx - a * 0.6f, cy + a)});
			}else if(e->Direction == ArrowDirection::Left){
				g->DrawLines(p, gcnew array<PointF>{PointF(cx + a * 0.6f, cy - a), PointF(cx - a * 0.6f, cy), PointF(cx + a * 0.6f, cy + a)});
			}else{
				g->DrawLines(p, gcnew array<PointF>{PointF(cx - a, cy - a * 0.5f), PointF(cx, cy + a * 0.5f), PointF(cx + a, cy - a * 0.5f)});
			}
			g->SmoothingMode = old;
			delete p;
		}
		virtual void OnRenderItemCheck(ToolStripItemImageRenderEventArgs ^e) override {
			Graphics ^g = e->Graphics;
			Rectangle r = e->ImageRectangle;
			float s = Sc(g);
			if(e->Item->Image != nullptr){ //the check is shown as a rounded highlight behind the icon
				Rectangle bg = r; bg.Inflate((int)(3 * s), (int)(3 * s));
				FillRound(g, bg, Pal::Pressed, 4.0f * s);
				return;
			}
			int px = r.Height;
			Bitmap ^b = Glyph::Render(0xE73E, px, e->Item->Enabled ? Pal::Fg : Pal::Disabled);
			g->DrawImage(b, r.X + (r.Width - px) / 2, r.Y);
		}
		virtual void OnRenderItemImage(ToolStripItemImageRenderEventArgs ^e) override {
			if(e->Image == nullptr)
				return;
			if(e->Item->Enabled){
				ToolStripRenderer::OnRenderItemImage(e);
				return;
			}
			ColorMatrix ^cm = gcnew ColorMatrix();
			cm->Matrix33 = 0.38f;
			ImageAttributes ^ia = gcnew ImageAttributes();
			ia->SetColorMatrix(cm);
			Rectangle r = e->ImageRectangle;
			e->Graphics->DrawImage(e->Image, r, 0, 0, e->Image->Width, e->Image->Height, GraphicsUnit::Pixel, ia);
			delete ia;
		}
		virtual void OnRenderItemText(ToolStripItemTextRenderEventArgs ^e) override {
			e->TextColor = e->Item->Enabled ? Pal::Fg : Pal::Disabled;
			ToolStripProfessionalRenderer::OnRenderItemText(e);
		}
	};

	//------------------------------------------------------------------------------------------------------------------
	// owner drawn controls
	//------------------------------------------------------------------------------------------------------------------
	public ref class KGroupBox : public GroupBox {
	public:
		KGroupBox(){
			SetStyle(ControlStyles::ResizeRedraw | ControlStyles::OptimizedDoubleBuffer | ControlStyles::AllPaintingInWmPaint, true);
		}
	protected:
		virtual void OnPaint(PaintEventArgs ^e) override {
			Graphics ^g = e->Graphics;
			float s = g->DpiX / 96.0f;
			g->SmoothingMode = SmoothingMode::AntiAlias;
			RectangleF r(0.5f, 0.5f, (float)Width - 1.5f, (float)Height - 1.5f);
			GraphicsPath ^p = RoundRect(r, 5.0f * s);
			SolidBrush ^fill = gcnew SolidBrush(Pal::Card);
			Pen ^pen = gcnew Pen(Pal::Border);
			g->FillPath(fill, p);
			g->DrawPath(pen, p);
			delete fill; delete pen; delete p;
			if(Text->Length > 0){
				System::Drawing::Font ^f = gcnew System::Drawing::Font(L"Segoe UI Semibold", Font->SizeInPoints, FontStyle::Regular, GraphicsUnit::Point);
				TextRenderer::DrawText(g, Text, f, Point((int)(9 * s), (int)(1 * s)), Enabled ? Pal::Fg : Pal::Disabled,
					TextFormatFlags::NoPrefix | TextFormatFlags::NoPadding | TextFormatFlags::SingleLine | TextFormatFlags::Top | TextFormatFlags::Left);
				delete f;
			}
		}
	};

	public ref class KTabControl : public TabControl {
	private:
		int hot;
	public:
		KTabControl(){
			hot = -1;
			SetStyle(ControlStyles::UserPaint | ControlStyles::ResizeRedraw | ControlStyles::OptimizedDoubleBuffer | ControlStyles::AllPaintingInWmPaint, true);
		}
	protected:
		virtual void OnMouseMove(MouseEventArgs ^e) override {
			TabControl::OnMouseMove(e);
			int h = -1;
			for(int i = 0; i < TabCount; ++i)
				if(GetTabRect(i).Contains(e->Location)){ h = i; break; }
			if(h != hot){ hot = h; Invalidate(); }
		}
		virtual void OnMouseLeave(EventArgs ^e) override {
			TabControl::OnMouseLeave(e);
			if(hot != -1){ hot = -1; Invalidate(); }
		}
		virtual void OnPaint(PaintEventArgs ^e) override {
			Graphics ^g = e->Graphics;
			float s = g->DpiX / 96.0f;
			g->Clear(Parent != nullptr ? Parent->BackColor : Pal::Bg);
			g->SmoothingMode = SmoothingMode::AntiAlias;
			int bottom = 0;
			for(int i = 0; i < TabCount; ++i){
				Rectangle rc = GetTabRect(i);
				bottom = Math::Max(bottom, rc.Bottom);
				bool sel = (i == SelectedIndex);
				if(!sel && i == hot){
					Rectangle hr = rc; hr.Inflate((int)(-2 * s), (int)(-3 * s));
					GraphicsPath ^hp = RoundRect(RectangleF((float)hr.X, (float)hr.Y, (float)hr.Width, (float)hr.Height), 4.0f * s);
					SolidBrush ^hb = gcnew SolidBrush(Pal::Hover);
					g->FillPath(hb, hp);
					delete hb; delete hp;
				}
				TextRenderer::DrawText(g, TabPages[i]->Text, sel ? gcnew System::Drawing::Font(L"Segoe UI Semibold", Font->SizeInPoints) : Font, rc,
					sel ? Pal::Fg : Pal::Muted,
					TextFormatFlags::HorizontalCenter | TextFormatFlags::VerticalCenter | TextFormatFlags::SingleLine | TextFormatFlags::NoPrefix | TextFormatFlags::EndEllipsis);
				if(sel){
					float w = Math::Min((float)rc.Width * 0.6f, 40.0f * s);
					SolidBrush ^ab = gcnew SolidBrush(Pal::Accent);
					GraphicsPath ^ap = RoundRect(RectangleF(rc.X + (rc.Width - w) / 2.0f, (float)rc.Bottom - 3.0f * s, w, 2.5f * s), 1.25f * s);
					g->FillPath(ab, ap);
					delete ab; delete ap;
				}
			}
			Pen ^dp = gcnew Pen(Pal::Divider);
			g->DrawLine(dp, 0, bottom, Width, bottom);
			delete dp;
		}
	};


	//list view that draws its group headers itself (the themed headers are unreadable in dark mode):
	//a semibold caption followed by a thin line
	public ref class KListView : public ListView {
	protected:
		virtual void WndProc(Message% m) override {
			if(m.Msg == 0x204E /*WM_REFLECT + WM_NOTIFY*/){
				NMHDR *nh = (NMHDR*)m.LParam.ToPointer();
				if(nh->code == NM_CUSTOMDRAW){
					NMLVCUSTOMDRAW *cd = (NMLVCUSTOMDRAW*)nh;
					if(cd->nmcd.dwDrawStage == CDDS_PREPAINT && cd->dwItemType == LVCDI_GROUP){
						DrawGroup(cd);
						m.Result = IntPtr(CDRF_SKIPDEFAULT);
						return;
					}
					if(cd->nmcd.dwDrawStage == CDDS_PREPAINT){
						ListView::WndProc(m);
						m.Result = IntPtr((int)m.Result | CDRF_NOTIFYITEMDRAW);
						return;
					}
				}
			}
			ListView::WndProc(m);
		}
	private:
		void DrawGroup(NMLVCUSTOMDRAW *cd){
			::HWND h = (::HWND)Handle.ToPointer();
			wchar_t buf[256]; buf[0] = 0;
			LVGROUP g; ZeroMemory(&g, sizeof(g));
			g.cbSize = sizeof(g); g.mask = LVGF_HEADER; g.pszHeader = buf; g.cchHeader = 255;
			SendMessage(h, LVM_GETGROUPINFO, (WPARAM)cd->nmcd.dwItemSpec, (LPARAM)&g);
			HDC dc = cd->nmcd.hdc;
			RECT rc; ZeroMemory(&rc, sizeof(rc));
			rc.top = LVGGR_HEADER;
			if(!SendMessage(h, LVM_GETGROUPRECT, (WPARAM)cd->nmcd.dwItemSpec, (LPARAM)&rc))
				rc = cd->nmcd.rc;
			HBRUSH bg = CreateSolidBrush(Pal::Ref(Pal::Content));
			FillRect(dc, &rc, bg);
			DeleteObject(bg);
			System::Drawing::Font ^f = gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0f, FontStyle::Regular, GraphicsUnit::Point);
			HFONT hf = (HFONT)f->ToHfont().ToPointer();
			HGDIOBJ old = SelectObject(dc, hf);
			SetBkMode(dc, TRANSPARENT);
			SetTextColor(dc, Pal::Ref(Pal::Muted));
			RECT tr = rc; tr.left += Pal::S(8);
			DrawTextW(dc, buf, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX | DT_END_ELLIPSIS);
			RECT cr = tr;
			DrawTextW(dc, buf, -1, &cr, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX | DT_CALCRECT);
			int x1 = cr.right + Pal::S(10), x2 = rc.right - Pal::S(10), y = (rc.top + rc.bottom) / 2;
			if(x2 > x1){
				HPEN pen = CreatePen(PS_SOLID, 1, Pal::Ref(Pal::Divider));
				HGDIOBJ op = SelectObject(dc, pen);
				MoveToEx(dc, x1, y, NULL); LineTo(dc, x2, y);
				SelectObject(dc, op); DeleteObject(pen);
			}
			SelectObject(dc, old);
			DeleteObject(hf);
			delete f;
		}
	};

	//flat progress bar (also does the marquee itself - the native one is not used for painting)
	public ref class KProgressBar : public ProgressBar {
	private:
		System::Windows::Forms::Timer ^timer;
		int lastValue;
		int phase;
	public:
		KProgressBar(){
			SetStyle(ControlStyles::UserPaint | ControlStyles::OptimizedDoubleBuffer | ControlStyles::AllPaintingInWmPaint | ControlStyles::ResizeRedraw, true);
			lastValue = -1; phase = 0;
			timer = gcnew System::Windows::Forms::Timer();
			timer->Interval = 40;
			timer->Tick += gcnew EventHandler(this, &KProgressBar::OnTick);
		}
	protected:
		property System::Windows::Forms::CreateParams ^CreateParams {
			virtual System::Windows::Forms::CreateParams ^get() override {
				System::Windows::Forms::CreateParams ^cp = ProgressBar::CreateParams::get();
				cp->Style &= ~WS_BORDER;                                  //no native frame: the bar is drawn completely here
				cp->ExStyle &= ~(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);
				return cp;
			}
		}
		//the native control puts WS_EX_STATICEDGE back from time to time (theme / DPI changes): a 1px sunken frame, grey at the
		//top/left and white at the bottom/right, ugly in dark mode. It is removed again whenever the frame is calculated or painted.
		void DropEdge(){
			if(!IsHandleCreated) return;
			::HWND h = (::HWND)Handle.ToPointer();
			LONG_PTR ex = GetWindowLongPtr(h, GWL_EXSTYLE);
			if(ex & (WS_EX_STATICEDGE | WS_EX_CLIENTEDGE)){
				SetWindowLongPtr(h, GWL_EXSTYLE, ex & ~(LONG_PTR)(WS_EX_STATICEDGE | WS_EX_CLIENTEDGE));
				SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
			}
		}
		virtual void WndProc(System::Windows::Forms::Message% m) override {
			if(m.Msg == WM_NCPAINT || m.Msg == WM_NCCALCSIZE)
				DropEdge();
			ProgressBar::WndProc(m);
		}
		virtual void OnHandleCreated(EventArgs ^e) override {
			ProgressBar::OnHandleCreated(e);
			DropEdge();
			timer->Start();
		}
		virtual void OnHandleDestroyed(EventArgs ^e) override { timer->Stop(); ProgressBar::OnHandleDestroyed(e); }
	public:
		~KProgressBar(){ if(timer != nullptr){ timer->Stop(); delete timer; timer = nullptr; } }
	protected:
		virtual void OnPaint(PaintEventArgs ^e) override {
			Graphics ^g = e->Graphics;
			float s = g->DpiX / 96.0f;
			g->Clear(Parent != nullptr ? Parent->BackColor : Pal::Bg);
			g->SmoothingMode = SmoothingMode::AntiAlias;
			float h = Math::Min((float)Height, 6.0f * s);
			float y = ((float)Height - h) / 2.0f;
			RectangleF track(0.0f, y, (float)Width, h);
			GraphicsPath ^tp = RoundRect(track, h / 2.0f);
			SolidBrush ^tb = gcnew SolidBrush(Pal::Dark ? Rgb(0x3A, 0x3A, 0x3A) : Rgb(0xD9, 0xD9, 0xD9));
			g->FillPath(tb, tp);
			delete tb; delete tp;
			SolidBrush ^fb = gcnew SolidBrush(Pal::Accent);
			if(Style == ProgressBarStyle::Marquee){
				float w = (float)Width * 0.3f;
				float x = ((float)(phase % 100) / 100.0f) * ((float)Width + w) - w;
				RectangleF seg(Math::Max(0.0f, x), y, Math::Min(x + w, (float)Width) - Math::Max(0.0f, x), h);
				if(seg.Width > 1.0f){
					GraphicsPath ^sp = RoundRect(seg, h / 2.0f);
					g->FillPath(fb, sp);
					delete sp;
				}
			}else{
				double range = (double)(Maximum - Minimum);
				double frac = range > 0 ? (double)(Value - Minimum) / range : 0.0;
				if(frac < 0.0) frac = 0.0;
				if(frac > 1.0) frac = 1.0;
				float w = (float)(frac * Width);
				if(w >= 1.0f){
					if(w < h) w = h;
					GraphicsPath ^fp = RoundRect(RectangleF(0.0f, y, w, h), h / 2.0f);
					g->FillPath(fb, fp);
					delete fp;
				}
			}
			delete fb;
		}
		void OnTick(Object ^sender, EventArgs ^e){
			if(Style == ProgressBarStyle::Marquee){
				phase += 2;
				Invalidate();
			}else{
				int v = Value;
				if(v != lastValue){ lastValue = v; Invalidate(); }
			}
		}
	};

	//------------------------------------------------------------------------------------------------------------------
	// theme
	//------------------------------------------------------------------------------------------------------------------
	public ref class Theme abstract sealed {
	public:
		//choices: 0 = follow Windows, 1 = light, 2 = dark
		static int Choice = 0;
		static bool EnvOverride = false;
		static KRenderer ^Renderer = nullptr;
		static System::Drawing::Icon ^AppIcon = nullptr;   //icon of the main window, shown by the dialogs

		//owner drawn items of the combo boxes in the dark theme (the native flat combo paints a bright accent block)
		static void ComboDrawItem(Object ^sender, DrawItemEventArgs ^e){
			ComboBox ^cb = dynamic_cast<ComboBox^>(sender);
			if(cb == nullptr || e->Index < 0) return;
			bool inList = (e->State & DrawItemState::ComboBoxEdit) == DrawItemState::None;
			bool sel = inList && (e->State & DrawItemState::Selected) == DrawItemState::Selected;
			Color back = sel ? Pal::Selected : Pal::Input;
			System::Drawing::SolidBrush ^bb = gcnew System::Drawing::SolidBrush(back);
			e->Graphics->FillRectangle(bb, e->Bounds);
			delete bb;
			String ^text = cb->GetItemText(cb->Items[e->Index]);
			System::Drawing::Rectangle r = e->Bounds;
			r.X += Pal::S(3); r.Width -= Pal::S(3);
			TextRenderer::DrawText(e->Graphics, text, cb->Font, r, Pal::Fg, TextFormatFlags::Left | TextFormatFlags::VerticalCenter | TextFormatFlags::EndEllipsis | TextFormatFlags::NoPrefix);
		}
	private:
		static Dictionary<ToolStripItem^, int> ^icons = gcnew Dictionary<ToolStripItem^, int>();
		static Dictionary<ToolStripItem^, int> ^iconSize = gcnew Dictionary<ToolStripItem^, int>();
		static System::Runtime::CompilerServices::ConditionalWeakTable<Control^, Object^> ^hooked = gcnew System::Runtime::CompilerServices::ConditionalWeakTable<Control^, Object^>();
		static System::Runtime::CompilerServices::ConditionalWeakTable<Form^, Object^> ^formHooked = gcnew System::Runtime::CompilerServices::ConditionalWeakTable<Form^, Object^>();

		static bool OsDark(){
			try{
				Object ^v = Microsoft::Win32::Registry::GetValue(L"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", nullptr);
				if(v != nullptr)
					return (int)v == 0;
			}catch(Exception ^){}
			return false;
		}
		static Color AccentFromOs(){
			try{
				Object ^v = Microsoft::Win32::Registry::GetValue(L"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\DWM", L"AccentColor", nullptr);
				if(v != nullptr){
					unsigned int abgr = (unsigned int)(int)v;
					return Color::FromArgb(255, (int)(abgr & 0xFF), (int)((abgr >> 8) & 0xFF), (int)((abgr >> 16) & 0xFF));
				}
			}catch(Exception ^){}
			return Rgb(0x00, 0x67, 0xC0);
		}
		static void ComputeColors(){
			Color acc = AccentFromOs();
			//keep the accent readable on the background of the current theme
			double lum = (0.2126 * acc.R + 0.7152 * acc.G + 0.0722 * acc.B) / 255.0;
			if(Pal::Dark && lum < 0.35)
				acc = Rgb(Math::Min(255, acc.R + 70), Math::Min(255, acc.G + 70), Math::Min(255, acc.B + 70));
			if(!Pal::Dark && lum > 0.65)
				acc = Rgb(acc.R * 6 / 10, acc.G * 6 / 10, acc.B * 6 / 10);
			Pal::Accent = acc;
			if(Pal::Dark){
				Pal::Bg = Rgb(0x20, 0x20, 0x20);
				Pal::Card = Rgb(0x2B, 0x2B, 0x2B);
				Pal::Content = Rgb(0x19, 0x19, 0x19);
				Pal::Input = Rgb(0x2D, 0x2D, 0x2D);
				Pal::Fg = Rgb(0xFF, 0xFF, 0xFF);
				Pal::Muted = Rgb(0xC5, 0xC5, 0xC5);
				Pal::Disabled = Rgb(0x7A, 0x7A, 0x7A);
				Pal::Border = Rgb(0x3F, 0x3F, 0x3F);
				Pal::Divider = Rgb(0x3A, 0x3A, 0x3A);
				Pal::Hover = Rgb(0x38, 0x38, 0x38);
				Pal::Pressed = Rgb(0x45, 0x45, 0x45);
				Pal::Link = Rgb(0x6C, 0xB8, 0xFF);
				Pal::Selected = Rgb(0x3A, 0x3A, 0x3A);
			}else{
				Pal::Bg = Rgb(0xF3, 0xF3, 0xF3);
				Pal::Card = Rgb(0xFF, 0xFF, 0xFF);
				Pal::Content = Rgb(0xFF, 0xFF, 0xFF);
				Pal::Input = Rgb(0xFF, 0xFF, 0xFF);
				Pal::Fg = Rgb(0x1A, 0x1A, 0x1A);
				Pal::Muted = Rgb(0x5F, 0x5F, 0x5F);
				Pal::Disabled = Rgb(0xA0, 0xA0, 0xA0);
				Pal::Border = Rgb(0xE0, 0xE0, 0xE0);
				Pal::Divider = Rgb(0xE0, 0xE0, 0xE0);
				Pal::Hover = Rgb(0xE6, 0xE6, 0xE6);
				Pal::Pressed = Rgb(0xD9, 0xD9, 0xD9);
				Pal::Link = Rgb(0x00, 0x5F, 0xB8);
				Pal::Selected = Rgb(0xE6, 0xE6, 0xE6);
			}
			double l2 = (0.2126 * acc.R + 0.7152 * acc.G + 0.0722 * acc.B) / 255.0;
			Pal::AccentText = l2 > 0.6 ? Rgb(0, 0, 0) : Rgb(255, 255, 255);
		}
		static bool Resolve(){
			return Choice == 2 ? true : (Choice == 1 ? false : OsDark());
		}
		static void SetFrameworkMode(){
			try{
				Application::SetColorMode(Choice == 2 ? SystemColorMode::Dark : (Choice == 1 ? SystemColorMode::Classic : SystemColorMode::System));
			}catch(Exception ^){}
		}

	public:
		// ---- persistence helpers: the registry value "skin" ----
		//legacy values: 0 = Professional, 1 = Professional light, 2 = System; new: 0 = system, 1 = light, 3 = dark (2 is read as system)
		static int ChoiceFromSetting(int stored){
			switch(stored){ case 1: return 1; case 3: return 2; default: return 0; }
		}
		static int SettingFromChoice(int choice){
			switch(choice){ case 1: return 1; case 2: return 3; default: return 0; }
		}

		static System::Drawing::Font ^UiFont(float pt, FontStyle style){
			return gcnew System::Drawing::Font(L"Segoe UI", pt, style, GraphicsUnit::Point);
		}

		//must be called before the first window is created
		static void Init(int storedSetting){
			Choice = ChoiceFromSetting(storedSetting);
			EnvOverride = false;
			String ^env = Environment::GetEnvironmentVariable(L"KGB_THEME");
			if(env != nullptr){
				env = env->Trim()->ToLowerInvariant();
				if(env == L"light"){ Choice = 1; EnvOverride = true; }
				else if(env == L"dark"){ Choice = 2; EnvOverride = true; }
				else if(env == L"system"){ Choice = 0; EnvOverride = true; }
			}
			Pal::Dark = Resolve();
			SetFrameworkMode();
			try{ Application::SetDefaultFont(UiFont(9.0f, FontStyle::Regular)); }catch(Exception ^){}
			ComputeColors();
			Renderer = gcnew KRenderer();
			ToolStripManager::Renderer = Renderer;
			Microsoft::Win32::SystemEvents::UserPreferenceChanged += gcnew Microsoft::Win32::UserPreferenceChangedEventHandler(&Theme::OnUserPreferenceChanged);
		}

		//change at run time (View -> Theme)
		static void SetChoice(int choice){
			if(!EnvOverride)
				Choice = choice;
			Pal::Dark = Resolve();
			SetFrameworkMode();
			ComputeColors();
			Glyph::ClearCache();
			Renderer = gcnew KRenderer();
			ToolStripManager::Renderer = Renderer;
			ApplyAll();
		}

		static void ReapplySystem(){
			try{ SetChoice(0); }catch(Exception ^){}
		}
		static void OnUserPreferenceChanged(Object ^sender, Microsoft::Win32::UserPreferenceChangedEventArgs ^e){
			//raised on the system events thread: switch the theme on the UI thread
			if(Choice == 0 && !EnvOverride && Resolve() != Pal::Dark && Application::OpenForms->Count > 0){
				try{ Application::OpenForms[0]->BeginInvoke(gcnew Action(&Theme::ReapplySystem)); }catch(Exception ^){}
			}
		}

		static void ApplyAll(){
			ReRenderIcons();
			for each(Form ^f in Application::OpenForms)
				Apply(f);
		}

		// ---- icons of tool strip items ----
		static void SetIcon(ToolStripItem ^item, int codepoint, int dip){
			icons[item] = codepoint;
			iconSize[item] = dip;
			RenderIcon(item);
		}
		static void RenderIcon(ToolStripItem ^item){
			int cp, dip;
			if(!icons->TryGetValue(item, cp)) return;
			iconSize->TryGetValue(item, dip);
			int px = Pal::S(dip);
			item->ImageScaling = ToolStripItemImageScaling::None;
			item->Image = Glyph::Render(cp, px, Pal::Fg);
		}
		static void ReRenderIcons(){
			for each(ToolStripItem ^it in gcnew List<ToolStripItem^>(icons->Keys))
				RenderIcon(it);
		}

		// ---- applying the theme to a form ----
		static void Register(Form ^f){
			Object ^o;
			if(!formHooked->TryGetValue(f, o)){
				formHooked->Add(f, gcnew Object());
				f->HandleCreated += gcnew EventHandler(&Theme::OnFormHandleCreated);
				if(Pal::Offscreen){
					if(!f->IsHandleCreated) f->ShowInTaskbar = false;
					f->Load += gcnew EventHandler(&Theme::OnFormPark);
					f->VisibleChanged += gcnew EventHandler(&Theme::OnFormPark);
					f->LocationChanged += gcnew EventHandler(&Theme::OnFormPark);
				}
				f->DpiChanged += gcnew DpiChangedEventHandler(&Theme::OnFormDpiChanged);
			}
			Pal::Dpi = f->DeviceDpi;
			if(AppIcon != nullptr && f->Icon == nullptr)
				f->Icon = AppIcon;
			Apply(f);
		}

		static void OnFormDpiChanged(Object ^sender, DpiChangedEventArgs ^e){
			Form ^f = dynamic_cast<Form^>(sender);
			Pal::Dpi = e->DeviceDpiNew;
			ReRenderIcons();
			if(f != nullptr){
				Apply(f);
				//(fonts are scaled by WinForms after this event: apply once more when they are)
				f->BeginInvoke(gcnew Action<Control^>(&Theme::Apply), gcnew cli::array<Object^>{f});
			}
		}

		static void OnFormHandleCreated(Object ^sender, EventArgs ^e){
			Form ^f = dynamic_cast<Form^>(sender);
			if(f != nullptr){
				NativeForm(f);
				if(Pal::Offscreen){
					Park(f);
				}
			}
		}

		//test hook (see Pal::Offscreen): keeps the form outside of every monitor
		static void Park(Form ^f){
			if(f->IsHandleCreated){   //(WinForms may rewrite the extended style while showing: set it every time)
				HWND h = (HWND)f->Handle.ToPointer();
				LONG_PTR ex = GetWindowLongPtr(h, GWL_EXSTYLE);
				LONG_PTR want = ex | WS_EX_NOACTIVATE;   //(no WS_EX_TOOLWINDOW: that would change the caption bar)
				if(want != ex) SetWindowLongPtr(h, GWL_EXSTYLE, want);
			}
			int x = System::Windows::Forms::SystemInformation::VirtualScreen.Right + 2000;
			if(f->Left >= x - 500 && f->WindowState == FormWindowState::Normal) return;
			if(f->WindowState != FormWindowState::Normal)
				f->WindowState = FormWindowState::Normal;
			f->StartPosition = FormStartPosition::Manual;
			f->Location = System::Drawing::Point(x, 100);
		}
		static void OnFormPark(Object ^sender, EventArgs ^e){
			Form ^f = dynamic_cast<Form^>(sender);
			if(f != nullptr) Park(f);
		}

		static void NativeForm(Form ^f){
			HWND h = (HWND)f->Handle.ToPointer();
			BOOL dark = Pal::Dark ? TRUE : FALSE;
			DwmSetWindowAttribute(h, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
			COLORREF cap = Pal::Ref(Pal::Bg), txt = Pal::Ref(Pal::Fg);
			DwmSetWindowAttribute(h, 35 /*DWMWA_CAPTION_COLOR*/, &cap, sizeof(cap));
			DwmSetWindowAttribute(h, 36 /*DWMWA_TEXT_COLOR*/, &txt, sizeof(txt));
			COLORREF brd = Pal::Ref(Pal::Border);
			DwmSetWindowAttribute(h, 34 /*DWMWA_BORDER_COLOR*/, &brd, sizeof(brd));
			//force the non-client area to repaint with the new colours
			if(f->Visible)
				SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
		}

		static void Apply(Control ^c){
			if(c == nullptr) return;
			Form ^f = dynamic_cast<Form^>(c);
			if(f != nullptr){
				f->BackColor = Pal::Bg;
				f->ForeColor = Pal::Fg;
				if(f->IsHandleCreated)
					NativeForm(f);
			}
			ApplyOne(c);
			for each(Control ^ch in c->Controls)
				Apply(ch);
			if(c->ContextMenuStrip != nullptr)
				ApplyStrip(c->ContextMenuStrip);
		}

		static bool IsLegacyFont(System::Drawing::Font ^f){
			return f->Name == L"Microsoft Sans Serif" || f->Name == L"MS Sans Serif" || f->Name == L"Tahoma" || f->Name == L"Microsoft Sans Serif";
		}

		static void ApplyOne(Control ^c){
			if(IsLegacyFont(c->Font))
				c->Font = UiFont(9.0f, c->Font->Style);

			//hook the creation of the handle for the native theme
			Object ^o;
			if(!hooked->TryGetValue(c, o)){
				hooked->Add(c, gcnew Object());
				c->HandleCreated += gcnew EventHandler(&Theme::OnHandleCreated);
			}

			ToolStrip ^ts = dynamic_cast<ToolStrip^>(c);
			if(ts != nullptr){
				ApplyStrip(ts);
				return;
			}
			Label ^lb = dynamic_cast<Label^>(c);
			LinkLabel ^ll = dynamic_cast<LinkLabel^>(c);
			if(ll != nullptr){
				ll->LinkColor = Pal::Link;
				ll->ActiveLinkColor = Pal::Accent;
				ll->VisitedLinkColor = Pal::Link;
				ll->ForeColor = Pal::Fg;
			}else if(lb != nullptr){
				lb->ForeColor = Pal::Fg;
			}
			TabPage ^tp = dynamic_cast<TabPage^>(c);
			if(tp != nullptr){
				tp->UseVisualStyleBackColor = false;
				tp->BackColor = Pal::Bg;
				tp->ForeColor = Pal::Fg;
			}
			TabControl ^tc = dynamic_cast<TabControl^>(c);
			if(tc != nullptr){
				tc->BackColor = Pal::Bg; tc->ForeColor = Pal::Fg;
			}
			GroupBox ^gb = dynamic_cast<GroupBox^>(c);
			if(gb != nullptr){
				gb->ForeColor = Pal::Fg; gb->BackColor = Pal::Card;
			}
			Button ^bt = dynamic_cast<Button^>(c);
			if(bt != nullptr){
				bt->UseVisualStyleBackColor = true;
				bt->ForeColor = Pal::Fg;
			}
			ButtonBase ^bb = dynamic_cast<ButtonBase^>(c);
			if(bb != nullptr && bt == nullptr){ //check boxes, radio buttons
				bb->ForeColor = Pal::Fg;
				bb->FlatStyle = FlatStyle::Standard;
			}
			TextBoxBase ^tb = dynamic_cast<TextBoxBase^>(c);
			if(tb != nullptr){
				tb->BackColor = Pal::Input; tb->ForeColor = Pal::Fg;
				if(tb->BorderStyle == BorderStyle::Fixed3D) tb->BorderStyle = BorderStyle::FixedSingle;
			}
			ComboBox ^cb = dynamic_cast<ComboBox^>(c);
			if(cb != nullptr){
				cb->BackColor = Pal::Input; cb->ForeColor = Pal::Fg;
				cb->FlatStyle = Pal::Dark ? FlatStyle::Flat : FlatStyle::Standard;
				cb->DrawItem -= gcnew DrawItemEventHandler(&Theme::ComboDrawItem);
				if(Pal::Dark && cb->DropDownStyle == ComboBoxStyle::DropDownList){
					cb->DrawMode = DrawMode::OwnerDrawFixed;
					cb->ItemHeight = cb->Font->Height + Pal::S(2);
					cb->DrawItem += gcnew DrawItemEventHandler(&Theme::ComboDrawItem);
				}else
					cb->DrawMode = DrawMode::Normal;
			}
			UpDownBase ^ud = dynamic_cast<UpDownBase^>(c);
			if(ud != nullptr){
				ud->BackColor = Pal::Input; ud->ForeColor = Pal::Fg;
				if(ud->BorderStyle == BorderStyle::Fixed3D) ud->BorderStyle = BorderStyle::FixedSingle;
			}
			ListBox ^lbx = dynamic_cast<ListBox^>(c);
			if(lbx != nullptr){
				lbx->BackColor = Pal::Input; lbx->ForeColor = Pal::Fg;
				if(lbx->BorderStyle == BorderStyle::Fixed3D) lbx->BorderStyle = BorderStyle::FixedSingle;
			}
			ListView ^lv = dynamic_cast<ListView^>(c);
			if(lv != nullptr){
				lv->BackColor = Pal::Content; lv->ForeColor = Pal::Fg;
				if(dynamic_cast<SplitterPanel^>(lv->Parent) != nullptr) lv->BorderStyle = BorderStyle::None;
				else if(lv->BorderStyle == BorderStyle::Fixed3D) lv->BorderStyle = BorderStyle::FixedSingle;
				lv->FullRowSelect = true;
			}
			TreeView ^tv = dynamic_cast<TreeView^>(c);
			if(tv != nullptr){
				tv->BackColor = Pal::Content; tv->ForeColor = Pal::Fg;
				if(dynamic_cast<SplitterPanel^>(tv->Parent) != nullptr) tv->BorderStyle = BorderStyle::None;
				else if(tv->BorderStyle == BorderStyle::Fixed3D) tv->BorderStyle = BorderStyle::FixedSingle;
				tv->ShowLines = false;
				tv->Indent = Pal::S(12);
				tv->HotTracking = true;
				tv->ItemHeight = Math::Max(tv->ItemHeight, Pal::S(22));
			}
			ProgressBar ^pb = dynamic_cast<ProgressBar^>(c);
			if(pb != nullptr && dynamic_cast<KProgressBar^>(c) == nullptr){
				pb->Style = (pb->Style == ProgressBarStyle::Marquee ? pb->Style : ProgressBarStyle::Continuous);
				pb->ForeColor = Pal::Accent;
				pb->BackColor = Pal::Dark ? Rgb(0x3A, 0x3A, 0x3A) : Rgb(0xD9, 0xD9, 0xD9);
			}
			SplitContainer ^sc = dynamic_cast<SplitContainer^>(c);
			if(sc != nullptr){
				sc->BackColor = Pal::Bg;
				sc->Panel1->BackColor = Pal::Bg;
				sc->Panel2->BackColor = Pal::Bg;
				sc->SplitterWidth = Math::Max(sc->SplitterWidth, Pal::S(6));
			}
			Panel ^pn = dynamic_cast<Panel^>(c);
			if(pn != nullptr && sc == nullptr && dynamic_cast<ToolStripContentPanel^>(c) == nullptr){
				if(pn->BorderStyle == BorderStyle::Fixed3D) pn->BorderStyle = BorderStyle::FixedSingle;
			}
			ToolStripContentPanel ^cp = dynamic_cast<ToolStripContentPanel^>(c);
			if(cp != nullptr){
				cp->BackColor = Pal::Bg;
				cp->Renderer = Renderer;
			}
			ToolStripPanel ^tsp = dynamic_cast<ToolStripPanel^>(c);
			if(tsp != nullptr){
				tsp->BackColor = Pal::Bg;
				tsp->Renderer = Renderer;
			}
			PictureBox ^pic = dynamic_cast<PictureBox^>(c);
			if(pic != nullptr){
				if(pic->BorderStyle == BorderStyle::Fixed3D) pic->BorderStyle = BorderStyle::None;
			}
			if(c->IsHandleCreated)
				NativeControl(c);
			c->Invalidate();
		}

		static void OnHandleCreated(Object ^sender, EventArgs ^e){
			Control ^c = dynamic_cast<Control^>(sender);
			if(c != nullptr)
				NativeControl(c);
		}

		static void SetTheme(HWND h, LPCWSTR dark, LPCWSTR light){
			SetWindowTheme(h, Pal::Dark ? dark : light, nullptr);
		}

		//SetWindowTheme / extended styles of the native controls
		static void NativeControl(Control ^c){
			HWND h = (HWND)c->Handle.ToPointer();
			ListView ^lv = dynamic_cast<ListView^>(c);
			if(lv != nullptr){
				SetTheme(h, L"DarkMode_Explorer", L"Explorer");
				HWND hdr = (HWND)SendMessage(h, LVM_GETHEADER, 0, 0);
				if(hdr != NULL)
					SetTheme(hdr, L"DarkMode_ItemsView", L"ItemsView");
				SendMessage(h, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_DOUBLEBUFFER, LVS_EX_DOUBLEBUFFER);
				return;
			}
			TreeView ^tv = dynamic_cast<TreeView^>(c);
			if(tv != nullptr){
				SetTheme(h, L"DarkMode_Explorer", L"Explorer");
				SendMessage(h, TVM_SETEXTENDEDSTYLE, TVS_EX_DOUBLEBUFFER | TVS_EX_FADEINOUTEXPANDOS | TVS_EX_AUTOHSCROLL, TVS_EX_DOUBLEBUFFER | TVS_EX_FADEINOUTEXPANDOS | TVS_EX_AUTOHSCROLL);
				//like the folder tree of Explorer: no horizontal scroll bar (deep nodes are scrolled into view while the mouse hovers)
				LONG_PTR st = GetWindowLongPtr(h, GWL_STYLE);
				if((st & TVS_NOHSCROLL) == 0){
					SetWindowLongPtr(h, GWL_STYLE, st | TVS_NOHSCROLL);
					SendMessage(h, WM_HSCROLL, SB_LEFT, 0);
					SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
				}
				return;
			}
			ComboBox ^cb = dynamic_cast<ComboBox^>(c);
			if(cb != nullptr){
				SetTheme(h, L"DarkMode_CFD", nullptr);
				COMBOBOXINFO ci; ci.cbSize = sizeof(ci);
				if(GetComboBoxInfo(h, &ci) && ci.hwndList != NULL)
					SetTheme(ci.hwndList, L"DarkMode_Explorer", L"Explorer");
				return;
			}
			if(dynamic_cast<TextBoxBase^>(c) != nullptr){
				SetTheme(h, L"DarkMode_Explorer", L"Explorer");
				return;
			}
			if(dynamic_cast<ListBox^>(c) != nullptr){
				SetTheme(h, L"DarkMode_Explorer", L"Explorer");
				return;
			}
			if(dynamic_cast<UpDownBase^>(c) != nullptr){
				SetTheme(h, L"DarkMode_Explorer", L"Explorer");
				return;
			}
			if(dynamic_cast<DateTimePicker^>(c) != nullptr){
				SetTheme(h, L"DarkMode_CFD", nullptr);
				return;
			}
			ProgressBar ^pb = dynamic_cast<ProgressBar^>(c);
			if(pb != nullptr){
				if(dynamic_cast<KProgressBar^>(c) == nullptr)
					SetWindowTheme(h, L"", L""); //classic, flat bar that honours BackColor / ForeColor
				return;
			}
			if(dynamic_cast<ButtonBase^>(c) != nullptr){
				SetTheme(h, L"DarkMode_Explorer", L"Explorer");
				return;
			}
		}

		// ---- tool strips ----
		static void ApplyStrip(ToolStrip ^ts){
			ts->Renderer = Renderer;
			ts->ForeColor = Pal::Fg;
			ts->Font = UiFont(9.0f, FontStyle::Regular);
			ToolStripDropDown ^dd = dynamic_cast<ToolStripDropDown^>(ts);
			ts->BackColor = (dd != nullptr ? Pal::Card : Pal::Bg);
			ts->GripStyle = ToolStripGripStyle::Hidden;
			StatusStrip ^ss = dynamic_cast<StatusStrip^>(ts);
			if(ss != nullptr)
				ss->SizingGrip = false;
			int ip = Pal::S(dd != nullptr || dynamic_cast<MenuStrip^>(ts) != nullptr ? 16 : 18);
			ts->ImageScalingSize = Size(ip, ip);
			if(dd == nullptr && ss == nullptr && dynamic_cast<MenuStrip^>(ts) == nullptr)
				ts->Padding = System::Windows::Forms::Padding(Pal::S(4), Pal::S(4), Pal::S(4), Pal::S(4));
			for each(ToolStripItem ^it in ts->Items)
				ApplyItem(it, dd != nullptr);
		}

		static void ApplyItem(ToolStripItem ^it, bool onDropDown){
			it->ForeColor = Pal::Fg;
			if(IsLegacyFont(it->Font))
				it->Font = UiFont(9.0f, it->Font->Style);
			ToolStripMenuItem ^mi = dynamic_cast<ToolStripMenuItem^>(it);
			ToolStripButton ^bt = dynamic_cast<ToolStripButton^>(it);
			ToolStripSplitButton ^sb = dynamic_cast<ToolStripSplitButton^>(it);
			if(mi != nullptr){
				mi->Padding = onDropDown ? System::Windows::Forms::Padding(Pal::S(2), Pal::S(5), Pal::S(2), Pal::S(5)) : System::Windows::Forms::Padding(Pal::S(8), Pal::S(4), Pal::S(8), Pal::S(4));
			}else if(bt != nullptr){
				bt->Padding = System::Windows::Forms::Padding(Pal::S(6));
			}else if(sb != nullptr){
				sb->Padding = System::Windows::Forms::Padding(Pal::S(3), Pal::S(6), Pal::S(3), Pal::S(6));
			}
			ToolStripSeparator ^sep = dynamic_cast<ToolStripSeparator^>(it);
			if(sep != nullptr)
				sep->Margin = System::Windows::Forms::Padding(Pal::S(4), Pal::S(3), Pal::S(4), Pal::S(3));
			ToolStripControlHost ^host = dynamic_cast<ToolStripControlHost^>(it);
			if(host != nullptr && host->Control != nullptr){
				ApplyOne(host->Control);
				ToolStripComboBox ^tcb = dynamic_cast<ToolStripComboBox^>(host);
				if(tcb != nullptr){
					tcb->Margin = System::Windows::Forms::Padding(Pal::S(2), 0, Pal::S(2), 0);
				}
			}
			ToolStripDropDownItem ^ddi = dynamic_cast<ToolStripDropDownItem^>(it);
			if(ddi != nullptr && ddi->DropDownItems->Count >= 0){
				ToolStripDropDown ^sub = ddi->DropDown;
				ApplyStrip(sub);
			}
		}
	};

	//------------------------------------------------------------------------------------------------------------------
	// screenshot harness (hidden switch --kgb-screenshots <outdir>): shows a form, captures it with PrintWindow and disposes it
	//------------------------------------------------------------------------------------------------------------------
	public ref class Shots abstract sealed {
	public:
		static int SimDpi = 0;          //> 96: simulate a monitor with that DPI (WM_DPICHANGED) before the capture
		static String ^OutDir = nullptr;
		static String ^App = L"app";

		static int Retries = 0;         //captures that had to be repeated because the first picture was blank
		static int BlankCount = 0;      //captures that came out as one single colour

		//true when the client area (x0, y0 = its origin inside the picture: the caption is not looked at) shows at most two
		//colours, i.e. the window did not paint its content
		static bool IsBlank(Bitmap ^bmp, int x0, int y0){
			Dictionary<int, int> ^seen = gcnew Dictionary<int, int>();
			for(int y = y0 + 2; y < bmp->Height - 2; y += 2)
				for(int x = x0 + 2; x < bmp->Width - 2; x += 2){
					seen[bmp->GetPixel(x, y).ToArgb()] = 1;
					if(seen->Count > 2)
						return false;
				}
			return true;
		}
		static void Log(String ^path, Bitmap ^bmp, int x0, int y0){
			bool blank = IsBlank(bmp, x0, y0);
			if(blank){ ++BlankCount; Console::Error->WriteLine(L"BLANK capture: " + path); }
			try{ System::IO::File::AppendAllText(System::IO::Path::Combine(OutDir, L"shots.log"), path + (blank ? L"  BLANK" : L"") + Environment::NewLine); }catch(Exception ^){}
		}

		static void Pump(int ms){
			DateTime end = DateTime::Now.AddMilliseconds(ms);
			while(DateTime::Now < end){
				Application::DoEvents();
				System::Threading::Thread::Sleep(15);
			}
		}

		static void Capture(Form ^f, String ^name){ Capture(f, name, nullptr); }

		//snapshot of a window that stays alive (menus): saved as <app>_<name>_<theme>.png
		static void CaptureWindow(Control ^c, String ^name){
			String ^theme = Pal::Dark ? L"dark" : L"light";
			String ^suffix = (SimDpi > 96 ? L"_" + (SimDpi * 100 / 96).ToString() : L"");
			String ^path = System::IO::Path::Combine(OutDir, App + L"_" + name + L"_" + theme + suffix + L".png");
			Bitmap ^bmp;
			ToolStripDropDown ^dd = dynamic_cast<ToolStripDropDown^>(c);
			if(dd != nullptr && !dd->Visible){
				//a menu is never really shown (a popup would be moved onto the visible screen): it is painted into a bitmap
				dd->PerformLayout();
				System::Drawing::Size sz = dd->GetPreferredSize(System::Drawing::Size::Empty);
				dd->Size = sz;
				bmp = gcnew Bitmap(sz.Width, sz.Height, PixelFormat::Format32bppArgb);
				dd->DrawToBitmap(bmp, System::Drawing::Rectangle(0, 0, sz.Width, sz.Height));
			}else{
				HWND h = (HWND)c->Handle.ToPointer();
				RECT rc; GetWindowRect(h, &rc);
				bmp = gcnew Bitmap(rc.right - rc.left, rc.bottom - rc.top, PixelFormat::Format32bppArgb);
				Graphics ^g = Graphics::FromImage(bmp);
				HDC dc = (HDC)g->GetHdc().ToPointer();
				PrintWindow(h, dc, 2);
				g->ReleaseHdc(IntPtr(dc));
				delete g;
			}
			bmp->Save(path, ImageFormat::Png);
			Log(path, bmp, 0, 0);
			delete bmp;
		}

		static void Capture(Form ^f, String ^name, Action<Form^> ^post){
			String ^theme = Pal::Dark ? L"dark" : L"light";
			String ^suffix = (SimDpi > 96 ? L"_" + (SimDpi * 100 / 96).ToString() : L"");
			String ^path = System::IO::Path::Combine(OutDir, App + L"_" + name + L"_" + theme + suffix + L".png");
			Pal::Offscreen = true;   //never on the visible screen, never activated (see Pal::Offscreen)
			Theme::Park(f);
			f->Show();
			Pump(900);
			if(post != nullptr){
				try{ post(f); }catch(Exception ^){}
				Pump(500);
			}
			HWND h = (HWND)f->Handle.ToPointer();
			if(SimDpi > 96){
				RECT r; GetWindowRect(h, &r);
				int w = (r.right - r.left) * SimDpi / Pal::Dpi, hh = (r.bottom - r.top) * SimDpi / Pal::Dpi;
				RECT sug; sug.left = r.left; sug.top = r.top; sug.right = r.left + w; sug.bottom = r.top + hh;
				SendMessage(h, WM_DPICHANGED, MAKEWPARAM(SimDpi, SimDpi), (LPARAM)&sug);
				Pump(900);
			}
			//an off-screen window sometimes answers PrintWindow with an unpainted client area: look at the result and, if the
			//client area shows (almost) one colour, repaint the window and take the picture again
			Bitmap ^bmp = nullptr;
			RECT rc;
			for(int attempt = 0; attempt < 5; ++attempt){
				GetWindowRect(h, &rc);
				int W = rc.right - rc.left, H = rc.bottom - rc.top;
				if(bmp != nullptr) delete bmp;
				bmp = gcnew Bitmap(W, H, PixelFormat::Format32bppArgb);
				Graphics ^g = Graphics::FromImage(bmp);
				HDC dc = (HDC)g->GetHdc().ToPointer();
				PrintWindow(h, dc, 2 /*PW_RENDERFULLCONTENT*/);
				g->ReleaseHdc(IntPtr(dc));
				delete g;
				System::Drawing::Point cl0 = f->PointToScreen(System::Drawing::Point(0, 0));
				if(!IsBlank(bmp, cl0.X - rc.left, cl0.Y - rc.top))
					break;
				Retries++;
				Console::Error->WriteLine(L"retry " + (attempt + 1).ToString() + L": " + name);
				f->Invalidate(true);
				f->Update();
				Pump(700);
			}
			bmp->Save(path, ImageFormat::Png);
			System::Drawing::Point cl = f->PointToScreen(System::Drawing::Point(0, 0));
			Log(path, bmp, cl.X - rc.left, cl.Y - rc.top);
			delete bmp;
			f->Hide();
			delete f;
		}
	};
}
