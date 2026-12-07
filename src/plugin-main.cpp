#include <obs-module.h>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-reflection-filter", "en-US")

extern struct obs_source_info reflection_filter_info;

MODULE_EXPORT const char *obs_module_description(void)
{
	return "Creates adjustable reflections of OBS video sources.";
}

bool obs_module_load(void)
{
	blog(LOG_INFO, "[OBS-Reflection-Filter] ========================================");
#ifdef PLUGIN_BUILD_VERSION
	blog(LOG_INFO, "[OBS-Reflection-Filter] Loading plugin version %s", PLUGIN_BUILD_VERSION);
#else
	blog(LOG_INFO, "[OBS-Reflection-Filter] Loading plugin (version unknown)");
#endif
	blog(LOG_INFO, "[OBS-Reflection-Filter] obs_module_load() entered.");
	obs_register_source(&reflection_filter_info);
	blog(LOG_INFO, "[OBS-Reflection-Filter] Registered source id='%s'.", reflection_filter_info.id);
	blog(LOG_INFO, "[OBS-Reflection-Filter] Plugin load completed.");
	return true;
}

void obs_module_unload(void)
{
	blog(LOG_INFO, "[OBS-Reflection-Filter] Plugin unloading.");
}
