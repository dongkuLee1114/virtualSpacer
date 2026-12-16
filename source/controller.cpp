//------------------------------------------------------------------------
// Copyright(c) 2025 My Plug-in Company.
//------------------------------------------------------------------------

#include "controller.h"
#include "cids.h"
#include "parameters.h"
#include "vstgui/plugin-bindings/vst3editor.h"
#include "pluginterfaces/base/ustring.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace MyCompanyName {

//------------------------------------------------------------------------
// Virtualspacer2Controller Implementation
//------------------------------------------------------------------------
tresult PLUGIN_API Virtualspacer2Controller::initialize (FUnknown* context)
{
	// Here the Plug-in will be instantiated

	//---do not forget to call parent ------
	tresult result = EditControllerEx1::initialize (context);
	if (result != kResultOk)
	{
		return result;
	}

    // --- 파라미터 등록 ---

    parameters.addParameter(
        STR16("Room Size"), nullptr,
        0, 0.5,
        ParameterInfo::kCanAutomate,
        kParamRoomSize);

    // Decay: 0~1 => 0.3~20s (기본값 4s ≈ 0.2)
    parameters.addParameter(
        STR16("Decay"), nullptr,
        0, 0.2,
        ParameterInfo::kCanAutomate,
        kParamDecay);

    parameters.addParameter(
        STR16("Pre-Delay"), nullptr,
        0, 0.0,
        ParameterInfo::kCanAutomate,
        kParamPreDelay);

    parameters.addParameter(
        STR16("Low Cut"), nullptr,
        0, 0.0,
        ParameterInfo::kCanAutomate,
        kParamLowCut);

    parameters.addParameter(
        STR16("High Cut"), nullptr,
        0, 0.0,
        ParameterInfo::kCanAutomate,
        kParamHighCut);

    // 0.0 = Mono, 1.0 = 150% 정도까지 갈 여유
    parameters.addParameter(
        STR16("Stereo Width (%)"), STR16("%"),
        0, 0.5,   // 기본값 50%
        ParameterInfo::kCanAutomate,
        kParamStereoWidth);

    // 0 = Early, 1 = Late, 기본 0.5
    parameters.addParameter(
        STR16("Early/Late Balance"), nullptr,
        0, 0.5,
        ParameterInfo::kCanAutomate,
        kParamEarlyLate);

    // Mix: 기본 50%
    parameters.addParameter(
        STR16("Mix"), nullptr,
        0, 0.5,
        ParameterInfo::kCanAutomate,
        kParamMix);

    return kResultOk;

	// Here you could register some parameters
}

//------------------------------------------------------------------------
tresult PLUGIN_API Virtualspacer2Controller::terminate ()
{
	// Here the Plug-in will be de-instantiated, last possibility to remove some memory!

	//---do not forget to call parent ------
	return EditControllerEx1::terminate ();
}

//------------------------------------------------------------------------
tresult PLUGIN_API Virtualspacer2Controller::setComponentState (IBStream* state)
{
	// Here you get the state of the component (Processor part)
	if (!state)
		return kResultFalse;

	return kResultOk;
}

//------------------------------------------------------------------------
tresult PLUGIN_API Virtualspacer2Controller::setState (IBStream* state)
{
	// Here you get the state of the controller

	return kResultTrue;
}

//------------------------------------------------------------------------
tresult PLUGIN_API Virtualspacer2Controller::getState (IBStream* state)
{
	// Here you are asked to deliver the state of the controller (if needed)
	// Note: the real state of your plug-in is saved in the processor

	return kResultTrue;
}

tresult PLUGIN_API Virtualspacer2Controller::getParamStringByValue(Vst::ParamID tag,
    Vst::ParamValue valueNormalized,
    Vst::String128 string)
{
    using namespace Vst;

    char txt[64] = {};

    switch (tag)
    {
    case kParamRoomSize:
    {
        // 0..1 -> 0~100%
        double pct = valueNormalized * 100.0;
        sprintf_s(txt, "%.0f %%", pct);
        break;
    }

    case kParamDecay:
    {
        // DSP 쪽과 동일한 매핑: 0.4 ~ 12.0 s (norm^2)
        double n = valueNormalized;
        double decayTime = 0.4 + (n * n) * 11.6;
        sprintf_s(txt, "%.2f s", decayTime);
        break;
    }

    case kParamPreDelay:
    {
        // 0..1 -> 0~200 ms
        double ms = valueNormalized * 200.0;
        sprintf_s(txt, "%.0f ms", ms);
        break;
    }

    case kParamLowCut:
    {
        // 20 ~ 500 Hz
        double hz = 20.0 + valueNormalized * 480.0;
        if (hz < 20.0) hz = 20.0;
        sprintf_s(txt, "%.0f Hz", hz);
        break;
    }

    case kParamHighCut:
    {
        // 3k ~ 20k (highCut 커질수록 더 낮은 컷오프)
        double hz = 20000.0 - valueNormalized * 17000.0;
        if (hz < 3000.0)  hz = 3000.0;
        if (hz > 20000.0) hz = 20000.0;
        sprintf_s(txt, "%.0f Hz", hz);
        break;
    }

    case kParamStereoWidth:
    {
        // 0..1 -> 0~100% 표시 (네가 원하면 0~200%로도 바꿀 수 있음)
        double pct = valueNormalized * 100.0;
        sprintf_s(txt, "%.0f %%", pct);
        break;
    }

    case kParamEarlyLate:
    {
        // 0 = Early 100%, 1 = Late 100%
        double early = (1.0 - valueNormalized) * 100.0;
        double late = valueNormalized * 100.0;
        sprintf_s(txt, "E %.0f / L %.0f", early, late);
        break;
    }

    case kParamMix:
    {
        double pct = valueNormalized * 100.0;
        sprintf_s(txt, "%.0f %%", pct);
        break;
    }

    default:
        // 나머지는 기본 구현
        return EditControllerEx1::getParamStringByValue(tag, valueNormalized, string);
    }

    Steinberg::UString(string, 128).fromAscii(txt);
    return kResultOk;
}

//------------------------------------------------------------------------
IPlugView* PLUGIN_API Virtualspacer2Controller::createView (FIDString name)
{
	// Here the Host wants to open your editor (if you have one)
	if (FIDStringsEqual (name, Vst::ViewType::kEditor))
	{
		// create your editor here and return a IPlugView ptr of it
		auto* view = new VSTGUI::VST3Editor (this, "view", "editor.uidesc");
		return view;
	}
	return nullptr;
}

//------------------------------------------------------------------------
} // namespace MyCompanyName
