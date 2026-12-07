#include <string.h>
#include <stdio.h>

using namespace std;

wstring convertUnits(__int64 value){
	wstring u[] = {L"B", L"KB", L"MB", L"GB", L"TB", L"PB", L"EB", L"ZB", L"JT"};//9
	long double tmp = (long double)value;
	int i;
	wchar_t out[32];
	for(i=0;tmp >= 1024.0f && i < 8;i++){
		tmp /= 1024.0f;
	}
	swprintf_s(out, sizeof(out)/sizeof(*out), L"%.1Lf%ws", tmp, u[i].c_str());
	return (wstring)out;
}

wstring convertAttributes(unsigned int attr){
	wstring out;

	out += (attr & _A_SUBDIR ? L"d" : L"-");
	out += (attr & _A_RDONLY ? L"r-" : L"rw");
	out += (attr & _A_ARCH ? L"a" : L"-");
	out += (attr & _A_HIDDEN ? L"h" : L"-");
	out += (attr & _A_SYSTEM ? L"s" : L"-");

	return out;
}

//Formats a duration as hh:mm:ss. Estimates can be absurd (e.g. "remaining time" while nothing has been
//compressed yet on a 200 GB input), so out-of-range values are shown as text instead of overflowing the
//buffer: the old fixed 16-char swprintf aborted the whole process (0xC0000409) on such values.
wstring convertTime(time_t t){
	if(t < 0)
		return L"--:--:--";
	const long long maxH = 99999;
	long long h = (long long)(t/3600);
	if(h > maxH)
		return L">99999:59:59";
	int m = (int)((t%3600)/60);
	int s = (int)(t%60);
	wchar_t out[32];
	swprintf_s(out, sizeof(out)/sizeof(*out), L"%02lld:%02d:%02d", h, m, s);
	return (wstring)out;
}