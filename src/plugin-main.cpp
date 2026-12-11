#include <obs-module.h>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-reflection-fx", "en-US")

extern struct obs_source_info fade_reflex_filter_info;

MODULE_EXPORT const char *obs_module_description(void)
{
	return "Creates a smooth, fading reflection beneath an OBS video source (Reflection FX).";
}

bool obs_module_load(void)
{
#ifdef PLUGIN_BUILD_VERSION
	blog(LOG_INFO, "[Reflection FX] loaded version %s", PLUGIN_BUILD_VERSION);
#else
	blog(LOG_INFO, "[Reflection FX] loaded version unknown");
#endif
	obs_register_source(&fade_reflex_filter_info);
	return true;
}

void obs_module_unload(void)
{
}
