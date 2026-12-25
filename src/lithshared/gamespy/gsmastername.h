// *********************************************************************** //
//
//  MODULE:   GSMASTERNAME (.H)  -- the modern build's default master server
//
//  PURPOSE:  M-P6-02. The one place that names the master server used when
//            MasterServer is not set. Everything that finds or shows the
//            master uses GSM_MasterName.
//
//  333networks (https://333networks.com) serves the GameSpy "version 1"
//  protocol: heartbeats on UDP port 27900, the list on TCP port 28900.
//
//  Before December 2026 the default was master.openspy.net. OpenSpy closed,
//  and its host names do not resolve. The game saves MasterServer, so an
//  older config can still hold that name: it is read as the default.
//
// *********************************************************************** //

#ifndef _GSMASTERNAME_H_
#define _GSMASTERNAME_H_

#ifdef NOLFSRC_MODERN

#include <string.h>

#define GSM_DEFAULT_MASTER		"master.333networks.com"
#define GSM_CLOSED_MASTER		"master.openspy.net"


// GSM_MasterName: the master a MasterServer value ("host" or "host:port")
// stands for. Empty, or the closed master with or without a port, is
// GSM_DEFAULT_MASTER; any other value is returned as it is.
static const char* GSM_MasterName(const char* sAddr)
{
	const int nClosed = sizeof(GSM_CLOSED_MASTER) - 1;

	if (!sAddr || !sAddr[0]) return(GSM_DEFAULT_MASTER);

	if (strnicmp(sAddr, GSM_CLOSED_MASTER, nClosed) == 0 &&
	    (sAddr[nClosed] == '\0' || sAddr[nClosed] == ':'))
	{
		return(GSM_DEFAULT_MASTER);
	}

	return(sAddr);
}

#endif // NOLFSRC_MODERN

#endif // _GSMASTERNAME_H_
