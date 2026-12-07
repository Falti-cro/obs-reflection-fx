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
	obs_register_source(&reflection_filter_info);
	return true;
}
