#pragma once

#pragma warning(disable:4786)

//#include <crtdbg.h>
#include <granny.h>
#include "../UserInterface/Locale_inc.h"
#include "../eterBase/Utils.h"
#include "../eterBase/Debug.h"
#include "../eterBase/Stl.h"

// Armadillo nanomite protection
#ifndef NANOBEGIN
	#ifdef __BORLANDC__
		#define NANOBEGIN     
		#define NANOEND       
	#else
		#define NANOBEGIN     
		#define NANOEND       
	#endif
#endif


#include "Util.h"
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
