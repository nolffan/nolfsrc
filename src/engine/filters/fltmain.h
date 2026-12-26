// The end of every filter: registers its two interfaces with the Miles
// Sound System, which loaded this file. See flt.h.

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
	RIB_INTERFACE_ENTRY FLT[] =
	{
		{ RIB_ATTRIBUTE, "Name",    PROVIDER_NAME,    RIB_STRING },
		{ RIB_ATTRIBUTE, "Version", PROVIDER_VERSION, RIB_HEX },
		FN(PROVIDER_query_attribute),
		FN(FLT_startup),
		FN(FLT_error),
		FN(FLT_shutdown),
		FN(FLT_open_driver),
		FN(FLT_close_driver),
		FN(FLT_premix_process),
		FN(FLT_postmix_process),
		FN(FLT_set_provider_preference),
#ifdef FILTER_OWN_DRIVER
		FILTER_ATTRIBUTES
#endif
	};
#ifndef FILTER_OWN_DRIVER
	RIB_INTERFACE_ENTRY FLTSMP[] =
	{
		FN(FLTSMP_open_sample),
		FN(FLTSMP_close_sample),
		FN(FLTSMP_sample_process),
		FN(FLTSMP_sample_attribute),
		FN(FLTSMP_set_sample_preference),
		FILTER_ATTRIBUTES
	};
#endif

	switch (reason)
	{
	case DLL_PROCESS_ATTACH:
		self = RIB_provider_library_handle();
		RIB_register_interface(self, "MSS pipeline filter", sizeof(FLT) / sizeof(FLT[0]), FLT);
#ifndef FILTER_OWN_DRIVER
		RIB_register_interface(self, "Pipeline filter sample services", sizeof(FLTSMP) / sizeof(FLTSMP[0]), FLTSMP);
#endif
		break;
	case DLL_PROCESS_DETACH:
		RIB_unregister_interface(self, 0, 0, 0);
		break;
	}
	return TRUE;
}
