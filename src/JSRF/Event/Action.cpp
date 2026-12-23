/* JSRF Decompilation: JSRF/Event/Action.cpp
CActBase, CDrawBase and CPlayerBase: the base classes that form the foundation
of the JSRF game code. CActMan and CActRoot (0x00012210 onwards) are a separate
object, JSRF/Event/ActMan.cpp: CActBase::CActBase and the drawMany* functions match
only when the CActMan functions they call are not in this translation unit
(docs/smilebit.md).

Definitions are not in address order. The compiler emits a function once its same-unit callees
are compiled, so this order gives the original's addresses (docs/layout.md).
CActBase::CActBase comes first, which is what places ??_GCActBase at 0x00011CE0; the exact
source order is not unique, only its result is checked.
*/

#include <string.h>
#include <stddef.h>
#include "Action.hpp"
#include "../Core/TickRate.hpp"
#include "ActSequence.hpp"
#include "../../MUSASHI/MMatrix.hpp"

// port: the action being drawn, for widescreen's HUD (src/JSRF/Event/HostGlue.cpp, host/device.cpp): set around
// each action's draw list, and given back when it returns, so a parent drawing after its children is its own again
CActBase * g_hostDrawAction;
#ifdef __ARM_ARCH_7A__   // (the Vita)
extern "C" void HostProfileEnter(void * object, int draw);   // vita/src/prof_vita.cpp
extern "C" void HostProfileLeave(void);
#else
#define HostProfileEnter(object, draw)
#define HostProfileLeave()
#endif
struct HostDrawScope {
	CActBase * previous;
	HostDrawScope(CActBase * action) : previous(g_hostDrawAction) { g_hostDrawAction = action; HostProfileEnter(action, 1); }
	~HostDrawScope() { HostProfileLeave(); g_hostDrawAction = previous; }
};

// Address: 0x00012100
// Status: matching
// With CActMan::InsertActionExecList defined in this unit the compiler uses
// its register usage here and saves edi before `mov esi, ecx`; the original
// was compiled without it (unit header).
CActBase::CActBase(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) {
	g_lpActMan->InsertActionExecList(ActID, this);

	this->m_lpParent        = NULL;
	this->m_lpChild         = NULL;
	this->m_lpSiblingBefore = NULL;
	this->m_lpSiblingNext   = NULL;
	this->m_ActID           = ActID;
	this->m_ActFlag         = ActFlag;

	this->insertActionTree(lpParent);

	this->m_dwZSort         = 0;
	this->m_dwDrawChildMask = 1;

	g_lpActMan->m_dwActCount += 1;
}

// Address: 0x00011000
// Status: matching
CActBase::~CActBase() {
	if (m_lpSiblingBefore) {
		// Link previous and next siblings up to each other, cutting
		// this object out of the linked list
		if (m_lpSiblingNext) m_lpSiblingNext->m_lpSiblingBefore = m_lpSiblingBefore;
		m_lpSiblingBefore->m_lpSiblingNext = m_lpSiblingNext;
	} else {
		// Since there's no previous sibling, the next sibling (if
		// there is one) won't have a previous sibling anymore
		if (m_lpSiblingNext) m_lpSiblingNext->m_lpSiblingBefore = NULL;

		// Since this is the first child, after deletion the first
		// child of the parent (or root if this is the current root)
		// will be the next sibling
		if (m_lpParent) m_lpParent->m_lpChild       = m_lpSiblingNext;
		else            g_lpActMan->m_lpActExecRoot = m_lpSiblingNext;
	}

	g_lpActMan->m_dwActCount--;
}

// Address: 0x00011070
// Status: matching
void CActBase::recursiveExec0Default() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			continue;
		}

		// call Exec0Default
		if (TickRateEnter(lpAct)) {
			IdentityMatrix();
			lpAct->Exec0Default();
			TickRateLeave();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->recursiveExec0Default();
		}
	}
}

// Address: 0x00011D00
// Status: matching
void CActBase::recursiveExec1Default() {
	CActBase* lpAct = this;
	while (lpAct) {
		CActBase* lpSibling = lpAct->m_lpSiblingNext;
		
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			if (g_tick60) {   // see deleteActionChild
				deleteActionChild(lpAct->m_lpChild);
				delete lpAct;
			}
		}

		else {
			if (TickRateEnter(lpAct)) {
				IdentityMatrix();
				lpAct->Exec1Default();
				TickRateLeave();
			}

			CActBase* lpChild = lpAct->m_lpChild;
			if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
				if (g_tick60) {   // see deleteActionChild
					deleteActionChild(lpChild);
					delete lpAct;
				}
			}
			
			else if (lpChild) {
				lpChild->recursiveExec1Default();
			}
		}
		
		lpAct = lpSibling;
	}
}

// Address: 0x000110A0
// Status: matching
// Draws the list starting at this (following m_lpDrawNext). When the first
// filter has any of the bits 0x1110, objects are queued in the sort list keyed
// by m_fZ and drawn back-to-front after sortDrawList; otherwise objects are
// drawn in list order. The second filter selects an extra draw with the
// object's stored translation applied.
// Register allocation here depends on CActMan::initSortDrawList being defined
// in another translation unit (ActMan.cpp); see the unit header.
void CActBase::drawManyDefault(
	eACTFLAG flagFilterAny1,
	int      drawArg1,
	int      drawArg2,
	eACTFLAG flagFilterAll,
	unsigned otherBitfieldFilterAny,
	eACTFLAG flagFilterNone,
	eACTFLAG flagFilterAny2
) {
	CActBase * lpAct;

	if (flagFilterAny1 & 0x1110) {
		g_lpActMan->initSortDrawList();
		if (this != NULL) {
			lpAct = this;
			do {
				if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
				    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
				    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
					PushMatrix();
					if ((lpAct->m_ActFlag & flagFilterNone) == 0) {
						{ HostDrawScope scope(lpAct); lpAct->DrawListDefault(drawArg1); }
						// The z key is built from the float's bit pattern:
						// negated for negative z, sign bit set otherwise
						if (lpAct->m_fZ >= 0.0f) {
							lpAct->m_dwZSort = *(DWORD *)&lpAct->m_fZ | 0x80000000;
						} else {
							lpAct->m_dwZSort = 0 - *(DWORD *)&lpAct->m_fZ;
						}
						g_lpActMan->InsertDrawSortList(lpAct);
					}
					PopMatrix();
				}
				lpAct = lpAct->m_lpDrawNext;
			} while (lpAct != NULL);
		}
		g_lpActMan->sortDrawList();
		lpAct = g_lpActMan->getSortList();
		if (lpAct != NULL) {
			do {
				PushMatrix();
				if ((lpAct->m_ActFlag & flagFilterAny2) != 0) {
					PushMatrix();
					SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
					{ HostDrawScope scope(lpAct); lpAct->DrawListDefault(drawArg2); }
					PopMatrix();
				}
				{ HostDrawScope scope(lpAct); lpAct->DrawListDefault(drawArg2); }
				PopMatrix();
				lpAct = lpAct->m_lpZSort;
			} while (lpAct != NULL);
		}
	} else {
		for (lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpDrawNext) {
			if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
			    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
			    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
				PushMatrix();
				if ((flagFilterNone & lpAct->m_ActFlag) == 0) {
					if ((flagFilterAny2 & lpAct->m_ActFlag) != 0) {
						PushMatrix();
						SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
						{ HostDrawScope scope(lpAct); lpAct->DrawListDefault(drawArg1); }
						PopMatrix();
					}
					{ HostDrawScope scope(lpAct); lpAct->DrawListDefault(drawArg1); }
				}
				PopMatrix();
			}
		}
	}
}

// Address: 0x00011220
// Status: matching
void CActBase::drawTreeDefault1() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (!(lpAct->m_ActFlag & eACTFLAG_DRAWTREE2)) {
			PushMatrix();
			{ HostDrawScope scope(lpAct); lpAct->DrawListDefault(0); }
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeDefault1();
		}
	}
}

// Address: 0x00011260
// Status: matching
void CActBase::drawTreeDefault2() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DRAWTREE2) {
			PushMatrix();
			{ HostDrawScope scope(lpAct); lpAct->DrawListDefault(0); }
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeDefault2();
		}
	}
}

// Address: 0x000112A0
// Status: matching
void CActBase::recursiveExec0Event() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			continue;
		}

		// call Exec0Event
		IdentityMatrix();
		if (TickRateEnter(lpAct)) { lpAct->Exec0Event(); TickRateLeave(); }

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->recursiveExec0Event();
		}
	}
}

// Address: 0x00011DA0
// Status: matching
void CActBase::recursiveExec1Event() {
	CActBase* lpAct = this;
	while (lpAct) {
		CActBase* lpSibling = lpAct->m_lpSiblingNext;
		
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			if (g_tick60) {   // see deleteActionChild
				deleteActionChild(lpAct->m_lpChild);
				delete lpAct;
			}
		}

		else {
			IdentityMatrix();
			if (TickRateEnter(lpAct)) { lpAct->Exec1Event(); TickRateLeave(); }

			CActBase* lpChild = lpAct->m_lpChild;
			if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
				if (g_tick60) {   // see deleteActionChild
					deleteActionChild(lpChild);
					delete lpAct;
				}
			}
			
			else if (lpChild) {
				lpChild->recursiveExec1Event();
			}
		}
		
		lpAct = lpSibling;
	}
}

// Address: 0x000112D0
// Status: matching
// Same as drawManyDefault with DrawListEvent.
void CActBase::drawManyEvent(
	eACTFLAG flagFilterAny1,
	int      drawArg1,
	int      drawArg2,
	eACTFLAG flagFilterAll,
	unsigned otherBitfieldFilterAny,
	eACTFLAG flagFilterNone,
	eACTFLAG flagFilterAny2
) {
	CActBase * lpAct;

	if (flagFilterAny1 & 0x1110) {
		g_lpActMan->initSortDrawList();
		if (this != NULL) {
			lpAct = this;
			do {
				if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
				    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
				    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
					PushMatrix();
					if ((lpAct->m_ActFlag & flagFilterNone) == 0) {
						lpAct->DrawListEvent(drawArg1);
						// The z key is built from the float's bit pattern:
						// negated for negative z, sign bit set otherwise
						if (lpAct->m_fZ >= 0.0f) {
							lpAct->m_dwZSort = *(DWORD *)&lpAct->m_fZ | 0x80000000;
						} else {
							lpAct->m_dwZSort = 0 - *(DWORD *)&lpAct->m_fZ;
						}
						g_lpActMan->InsertDrawSortList(lpAct);
					}
					PopMatrix();
				}
				lpAct = lpAct->m_lpDrawNext;
			} while (lpAct != NULL);
		}
		g_lpActMan->sortDrawList();
		lpAct = g_lpActMan->getSortList();
		if (lpAct != NULL) {
			do {
				PushMatrix();
				if ((lpAct->m_ActFlag & flagFilterAny2) != 0) {
					PushMatrix();
					SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
					lpAct->DrawListEvent(drawArg2);
					PopMatrix();
				}
				lpAct->DrawListEvent(drawArg2);
				PopMatrix();
				lpAct = lpAct->m_lpZSort;
			} while (lpAct != NULL);
		}
	} else {
		for (lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpDrawNext) {
			if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
			    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
			    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
				PushMatrix();
				if ((flagFilterNone & lpAct->m_ActFlag) == 0) {
					if ((flagFilterAny2 & lpAct->m_ActFlag) != 0) {
						PushMatrix();
						SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
						lpAct->DrawListEvent(drawArg1);
						PopMatrix();
					}
					lpAct->DrawListEvent(drawArg1);
				}
				PopMatrix();
			}
		}
	}
}

// Address: 0x00011450
// Status: matching
void CActBase::drawTreeEvent1() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (!(lpAct->m_ActFlag & eACTFLAG_DRAWTREE2)) {
			PushMatrix();
			lpAct->DrawListEvent(0);
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeEvent1();
		}
	}
}

// Address: 0x00011490
// Status: matching
void CActBase::drawTreeEvent2() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DRAWTREE2) {
			PushMatrix();
			lpAct->DrawListEvent(0);
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeEvent2();
		}
	}
}

// Address: 0x000114D0
// Status: matching
void CActBase::recursiveExec0CoveredPause() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			continue;
		}

		// call Exec0CoveredPause
		IdentityMatrix();
		if (TickRateEnter(lpAct)) { lpAct->Exec0CoveredPause(); TickRateLeave(); }

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->recursiveExec0CoveredPause();
		}
	}
}

// Address: 0x00011E40
// Status: matching
void CActBase::recursiveExec1CoveredPause() {
	CActBase* lpAct = this;
	while (lpAct) {
		CActBase* lpSibling = lpAct->m_lpSiblingNext;
		
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			if (g_tick60) {   // see deleteActionChild
				deleteActionChild(lpAct->m_lpChild);
				delete lpAct;
			}
		}

		else {
			IdentityMatrix();
			if (TickRateEnter(lpAct)) { lpAct->Exec1CoveredPause(); TickRateLeave(); }

			CActBase* lpChild = lpAct->m_lpChild;
			if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
				if (g_tick60) {   // see deleteActionChild
					deleteActionChild(lpChild);
					delete lpAct;
				}
			}
			
			else if (lpChild) {
				lpChild->recursiveExec1CoveredPause();
			}
		}
		
		lpAct = lpSibling;
	}
}

// Address: 0x00011500
// Status: matching
// Same as drawManyDefault with DrawListCoveredPause.
void CActBase::drawManyCoveredPause(
	eACTFLAG flagFilterAny1,
	int      drawArg1,
	int      drawArg2,
	eACTFLAG flagFilterAll,
	unsigned otherBitfieldFilterAny,
	eACTFLAG flagFilterNone,
	eACTFLAG flagFilterAny2
) {
	CActBase * lpAct;

	if (flagFilterAny1 & 0x1110) {
		g_lpActMan->initSortDrawList();
		if (this != NULL) {
			lpAct = this;
			do {
				if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
				    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
				    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
					PushMatrix();
					if ((lpAct->m_ActFlag & flagFilterNone) == 0) {
						lpAct->DrawListCoveredPause(drawArg1);
						// The z key is built from the float's bit pattern:
						// negated for negative z, sign bit set otherwise
						if (lpAct->m_fZ >= 0.0f) {
							lpAct->m_dwZSort = *(DWORD *)&lpAct->m_fZ | 0x80000000;
						} else {
							lpAct->m_dwZSort = 0 - *(DWORD *)&lpAct->m_fZ;
						}
						g_lpActMan->InsertDrawSortList(lpAct);
					}
					PopMatrix();
				}
				lpAct = lpAct->m_lpDrawNext;
			} while (lpAct != NULL);
		}
		g_lpActMan->sortDrawList();
		lpAct = g_lpActMan->getSortList();
		if (lpAct != NULL) {
			do {
				PushMatrix();
				if ((lpAct->m_ActFlag & flagFilterAny2) != 0) {
					PushMatrix();
					SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
					lpAct->DrawListCoveredPause(drawArg2);
					PopMatrix();
				}
				lpAct->DrawListCoveredPause(drawArg2);
				PopMatrix();
				lpAct = lpAct->m_lpZSort;
			} while (lpAct != NULL);
		}
	} else {
		for (lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpDrawNext) {
			if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
			    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
			    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
				PushMatrix();
				if ((flagFilterNone & lpAct->m_ActFlag) == 0) {
					if ((flagFilterAny2 & lpAct->m_ActFlag) != 0) {
						PushMatrix();
						SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
						lpAct->DrawListCoveredPause(drawArg1);
						PopMatrix();
					}
					lpAct->DrawListCoveredPause(drawArg1);
				}
				PopMatrix();
			}
		}
	}
}

// Address: 0x00011680
// Status: matching
void CActBase::drawTreeCoveredPause1() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (!(lpAct->m_ActFlag & eACTFLAG_DRAWTREE2)) {
			PushMatrix();
			lpAct->DrawListCoveredPause(0);
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeCoveredPause1();
		}
	}
}

// Address: 0x000116C0
// Status: matching
void CActBase::drawTreeCoveredPause2() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DRAWTREE2) {
			PushMatrix();
			lpAct->DrawListCoveredPause(0);
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeCoveredPause2();
		}
	}
}

// Address: 0x00011700
// Status: matching
void CActBase::recursiveExec0FreezeCam() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			continue;
		}

		// call Exec0FreezeCam
		IdentityMatrix();
		if (TickRateEnter(lpAct)) { lpAct->Exec0FreezeCam(); TickRateLeave(); }

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->recursiveExec0FreezeCam();
		}
	}
}

// Address: 0x00011EE0
// Status: matching
void CActBase::recursiveExec1FreezeCam() {
	CActBase* lpAct = this;
	while (lpAct) {
		CActBase* lpSibling = lpAct->m_lpSiblingNext;
		
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			if (g_tick60) {   // see deleteActionChild
				deleteActionChild(lpAct->m_lpChild);
				delete lpAct;
			}
		}

		else {
			IdentityMatrix();
			if (TickRateEnter(lpAct)) { lpAct->Exec1FreezeCam(); TickRateLeave(); }

			CActBase* lpChild = lpAct->m_lpChild;
			if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
				if (g_tick60) {   // see deleteActionChild
					deleteActionChild(lpChild);
					delete lpAct;
				}
			}
			
			else if (lpChild) {
				lpChild->recursiveExec1FreezeCam();
			}
		}
		
		lpAct = lpSibling;
	}
}

// Address: 0x00011730
// Status: matching
// Same as drawManyDefault with DrawListFreezeCam.
void CActBase::drawManyFreezeCam(
	eACTFLAG flagFilterAny1,
	int      drawArg1,
	int      drawArg2,
	eACTFLAG flagFilterAll,
	unsigned otherBitfieldFilterAny,
	eACTFLAG flagFilterNone,
	eACTFLAG flagFilterAny2
) {
	CActBase * lpAct;

	if (flagFilterAny1 & 0x1110) {
		g_lpActMan->initSortDrawList();
		if (this != NULL) {
			lpAct = this;
			do {
				if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
				    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
				    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
					PushMatrix();
					if ((lpAct->m_ActFlag & flagFilterNone) == 0) {
						lpAct->DrawListFreezeCam(drawArg1);
						// The z key is built from the float's bit pattern:
						// negated for negative z, sign bit set otherwise
						if (lpAct->m_fZ >= 0.0f) {
							lpAct->m_dwZSort = *(DWORD *)&lpAct->m_fZ | 0x80000000;
						} else {
							lpAct->m_dwZSort = 0 - *(DWORD *)&lpAct->m_fZ;
						}
						g_lpActMan->InsertDrawSortList(lpAct);
					}
					PopMatrix();
				}
				lpAct = lpAct->m_lpDrawNext;
			} while (lpAct != NULL);
		}
		g_lpActMan->sortDrawList();
		lpAct = g_lpActMan->getSortList();
		if (lpAct != NULL) {
			do {
				PushMatrix();
				if ((lpAct->m_ActFlag & flagFilterAny2) != 0) {
					PushMatrix();
					SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
					lpAct->DrawListFreezeCam(drawArg2);
					PopMatrix();
				}
				lpAct->DrawListFreezeCam(drawArg2);
				PopMatrix();
				lpAct = lpAct->m_lpZSort;
			} while (lpAct != NULL);
		}
	} else {
		for (lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpDrawNext) {
			if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
			    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
			    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
				PushMatrix();
				if ((flagFilterNone & lpAct->m_ActFlag) == 0) {
					if ((flagFilterAny2 & lpAct->m_ActFlag) != 0) {
						PushMatrix();
						SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
						lpAct->DrawListFreezeCam(drawArg1);
						PopMatrix();
					}
					lpAct->DrawListFreezeCam(drawArg1);
				}
				PopMatrix();
			}
		}
	}
}

// Address: 0x000118B0
// Status: matching
void CActBase::drawTreeFreezeCam1() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (!(lpAct->m_ActFlag & eACTFLAG_DRAWTREE2)) {
			PushMatrix();
			lpAct->DrawListFreezeCam(0);
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeFreezeCam1();
		}
	}
}

// Address: 0x000118F0
// Status: matching
void CActBase::drawTreeFreezeCam2() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DRAWTREE2) {
			PushMatrix();
			lpAct->DrawListFreezeCam(0);
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeFreezeCam2();
		}
	}
}

// Address: 0x00011930
// Status: matching
void CActBase::recursiveExec0UncoveredPause() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			continue;
		}

		// call Exec0UncoveredPause
		IdentityMatrix();
		if (TickRateEnter(lpAct)) { lpAct->Exec0UncoveredPause(); TickRateLeave(); }

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->recursiveExec0UncoveredPause();
		}
	}
}

// Address: 0x00011F80
// Status: matching
void CActBase::recursiveExec1UncoveredPause() {
	CActBase* lpAct = this;
	while (lpAct) {
		CActBase* lpSibling = lpAct->m_lpSiblingNext;
		
		if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
			if (g_tick60) {   // see deleteActionChild
				deleteActionChild(lpAct->m_lpChild);
				delete lpAct;
			}
		}

		else {
			IdentityMatrix();
			if (TickRateEnter(lpAct)) { lpAct->Exec1UncoveredPause(); TickRateLeave(); }

			CActBase* lpChild = lpAct->m_lpChild;
			if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
				if (g_tick60) {   // see deleteActionChild
					deleteActionChild(lpChild);
					delete lpAct;
				}
			}
			
			else if (lpChild) {
				lpChild->recursiveExec1UncoveredPause();
			}
		}
		
		lpAct = lpSibling;
	}
}

// Address: 0x00011960
// Status: matching
// Same as drawManyDefault with DrawListUncoveredPause.
void CActBase::drawManyUncoveredPause(
	eACTFLAG flagFilterAny1,
	int      drawArg1,
	int      drawArg2,
	eACTFLAG flagFilterAll,
	unsigned otherBitfieldFilterAny,
	eACTFLAG flagFilterNone,
	eACTFLAG flagFilterAny2
) {
	CActBase * lpAct;

	if (flagFilterAny1 & 0x1110) {
		g_lpActMan->initSortDrawList();
		if (this != NULL) {
			lpAct = this;
			do {
				if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
				    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
				    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
					PushMatrix();
					if ((lpAct->m_ActFlag & flagFilterNone) == 0) {
						lpAct->DrawListUncoveredPause(drawArg1);
						// The z key is built from the float's bit pattern:
						// negated for negative z, sign bit set otherwise
						if (lpAct->m_fZ >= 0.0f) {
							lpAct->m_dwZSort = *(DWORD *)&lpAct->m_fZ | 0x80000000;
						} else {
							lpAct->m_dwZSort = 0 - *(DWORD *)&lpAct->m_fZ;
						}
						g_lpActMan->InsertDrawSortList(lpAct);
					}
					PopMatrix();
				}
				lpAct = lpAct->m_lpDrawNext;
			} while (lpAct != NULL);
		}
		g_lpActMan->sortDrawList();
		lpAct = g_lpActMan->getSortList();
		if (lpAct != NULL) {
			do {
				PushMatrix();
				if ((lpAct->m_ActFlag & flagFilterAny2) != 0) {
					PushMatrix();
					SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
					lpAct->DrawListUncoveredPause(drawArg2);
					PopMatrix();
				}
				lpAct->DrawListUncoveredPause(drawArg2);
				PopMatrix();
				lpAct = lpAct->m_lpZSort;
			} while (lpAct != NULL);
		}
	} else {
		for (lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpDrawNext) {
			if ((flagFilterAny1 & lpAct->m_ActFlag) != 0 &&
			    (lpAct->m_dwDrawChildMask & otherBitfieldFilterAny) != 0 &&
			    (lpAct->m_ActFlag & flagFilterAll) == flagFilterAll) {
				PushMatrix();
				if ((flagFilterNone & lpAct->m_ActFlag) == 0) {
					if ((flagFilterAny2 & lpAct->m_ActFlag) != 0) {
						PushMatrix();
						SetTranslateTransformedCoord(lpAct->m_vSomeTranslation);
						lpAct->DrawListUncoveredPause(drawArg1);
						PopMatrix();
					}
					lpAct->DrawListUncoveredPause(drawArg1);
				}
				PopMatrix();
			}
		}
	}
}

// Address: 0x00011AE0
// Status: matching
void CActBase::drawTreeUncoveredPause1() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (!(lpAct->m_ActFlag & eACTFLAG_DRAWTREE2)) {
			PushMatrix();
			lpAct->DrawListUncoveredPause(0);
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeUncoveredPause1();
		}
	}
}

// Address: 0x00011B20
// Status: matching
void CActBase::drawTreeUncoveredPause2() {
	for (CActBase* lpAct = this; lpAct != NULL; lpAct = lpAct->m_lpSiblingNext) {
		if (lpAct->m_ActFlag & eACTFLAG_DRAWTREE2) {
			PushMatrix();
			lpAct->DrawListUncoveredPause(0);
			PopMatrix();
		}

		// recurse down the tree
		if (lpAct->m_lpChild) {
			lpAct->m_lpChild->drawTreeUncoveredPause2();
		}
	}
}

// Address: 0x00012020
// Status: matching
void CActBase::insertActionTree(CActBase * lpParent) {
	if (lpParent) {
		// give ourselves the CAMERACHILD flag if we are a child of the camera
		if (lpParent->m_ActFlag & (eACTFLAG_CAMERACHILD | eACTFLAG_CAMERA)) {
			m_ActFlag = eACTFLAG(m_ActFlag | eACTFLAG_CAMERACHILD);
		}

		// if the parent already has children then we make ourselves a sibling
		CActBase* lpChild = lpParent->m_lpChild;
		if (lpChild) {
			while (lpChild->m_lpSiblingNext) {
				lpChild = lpChild->m_lpSiblingNext;
			}

			lpChild->m_lpSiblingNext = this;
			m_lpSiblingBefore = lpChild;
			m_lpParent = lpParent;
			g_lpActMan->InsertDrawList(this);
			return;
		}

		// we are the first child
		lpParent->m_lpChild = this;
		m_lpParent = lpParent;
		g_lpActMan->InsertDrawList(this);
		return;
	}

	// if there's a root object and our parent is NULL, make ourselves a child of ActSequence
	if (g_lpActMan->m_lpActExecRoot) {
		CActBase* lpActSequence = g_lpActMan->GetAction(eACTID_ACTSEQUENCE);
		if (lpActSequence->m_lpChild) {
			insertActionTreeSub(lpActSequence->m_lpChild, lpActSequence);
			g_lpActMan->InsertDrawList(this);
			return;
		}

		lpActSequence->m_lpChild = this;
		m_lpParent = lpActSequence;
		g_lpActMan->InsertDrawList(this);
		return;
	}

	// otherwise make ourselves the root object
	g_lpActMan->m_lpActExecRoot = this;
	m_lpParent = NULL;
	g_lpActMan->InsertDrawList(this);
}

// Address: 0x00011B60
// Status: matching
void CActBase::insertActionTreeSub(CActBase * lpSibling, CActBase * lpParent) {
	while (lpSibling->m_lpSiblingNext) {
		lpSibling = lpSibling->m_lpSiblingNext;
	}

	lpSibling->m_lpSiblingNext = this;
	m_lpSiblingBefore = lpSibling;
	m_lpParent = lpParent;
}

// Address: 0x00011B90
// Status: matching
// Port: an action flagged for deletion is freed on the 60 Hz frames alone (the g_tick60 tests in the recursiveExec1s),
// when the collision manager has just forgotten what it registered. Freed on a tick between, by a player's pickup or
// its own end, it stayed in the lists the collision manager walks on the ticks left of the frame. Until then it is
// skipped with its children, as it is in the Exec0s.
inline void CActBase::deleteActionChild(CActBase * lpChild) {
	while (lpChild) {
		// save pointer before deletion
		CActBase* lpSibling = lpChild->m_lpSiblingNext;

		// delete any more children
		if (lpChild->m_lpChild) {
			deleteActionChild(lpChild->m_lpChild);
		}

		// delete this and go to next sibling
		delete lpChild;
		lpChild = lpSibling;
	}
}

// Address: 0x00011BD0
// Status: matching
CActBase * CActBase::getParentAction() {
	return this->m_lpParent;
}

// Address: 0x00011BE0
// Status: matching
void CActBase::SetDelete(CActBase * lpAct) {
	if (lpAct->m_ActFlag & eACTFLAG_DELETE) {
		return;
	}

	lpAct->m_ActFlag = eACTFLAG(lpAct->m_ActFlag | eACTFLAG_DELETE);
	g_lpActMan->DeleteDrawList(lpAct);
	g_lpActMan->FreeActID(lpAct->m_ActID);
}

// Address: 0x00011C20
// Status: matching
void CActBase::SetDeleteChild(CActBase * lpChild) {
	if (lpChild != NULL) do {
		if (!(lpChild->m_ActFlag & eACTFLAG_DELETE)) {
			lpChild->m_ActFlag = eACTFLAG(lpChild->m_ActFlag | eACTFLAG_DELETE);
			g_lpActMan->DeleteDrawList(lpChild);
			g_lpActMan->FreeActID(lpChild->m_ActID);
		}

		this->SetDeleteChild(lpChild->m_lpChild);
		lpChild = lpChild->m_lpSiblingNext;
	} while (lpChild != NULL);
}

// Folded with 0x00011C80 by identical-code folding
void CActBase::DrawListEvent(unsigned phase) {}

// Folded with 0x00011C80 by identical-code folding
void CActBase::DrawListCoveredPause(unsigned phase) {}

// Folded with 0x00011C80 by identical-code folding
void CActBase::DrawListUncoveredPause(unsigned phase) {}

// Folded with 0x00011C80 by identical-code folding
void CActBase::DrawListFreezeCam(unsigned phase) {}

// Address: 0x00011C80
// Status: matching
// Symbol: ?DrawListDefault@CActBase@@UAEXI@Z
void CActBase::DrawListDefault(unsigned phase) {}

// Address: 0x00011C90
// Status: matching
// Symbol: ?Exec0Default@CActBase@@UAEXXZ
void CActBase::Exec0Default() {}

// Folded with 0x00011C90 by identical-code folding
void CActBase::Exec1Default() {}

// Folded with 0x00011C90 by identical-code folding
void CActBase::Exec0Event() {}

// Folded with 0x00011C90 by identical-code folding
void CActBase::Exec1Event() {}

// Folded with 0x00011C90 by identical-code folding
void CActBase::Exec0CoveredPause() {}

// Folded with 0x00011C90 by identical-code folding
void CActBase::Exec1CoveredPause() {}

// Folded with 0x00011C90 by identical-code folding
void CActBase::Exec0FreezeCam() {}

// Folded with 0x00011C90 by identical-code folding
void CActBase::Exec1FreezeCam() {}

// Folded with 0x00011C90 by identical-code folding
void CActBase::Exec0UncoveredPause() {}

// Folded with 0x00011C90 by identical-code folding
void CActBase::Exec1UncoveredPause() {}

// Address: 0x00011CA0
// Status: matching
void CDrawBase::copySomeVectors() {
	savedCameraPosition_MAYBE[0] = cameraPosition[0];
	savedCameraPosition_MAYBE[1] = cameraPosition[1];
	savedCameraPosition_MAYBE[2] = cameraPosition[2];

	savedCameraTarget_MAYBE[0] = cameraTarget[0];
	savedCameraTarget_MAYBE[1] = cameraTarget[1];
	savedCameraTarget_MAYBE[2] = cameraTarget[2];

	cameraFov = savedCameraFov_MAYBE;
	cameraRoll = savedCameraRoll_MAYBE;
}

// Address: 0x00011CE0
// Status: matching
// CActBase::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00012170
// Status: matching
CDrawBase::CDrawBase(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) :
	CActBase(lpParent, ActID, ActFlag) {
	this->m_dwDrawChildMask = 7;
	this->m_SomeActID       = eACTID(0);
}

// Address: 0x000121B0
// Status: matching
// Symbol: ??_GCDrawBase@@UAEPAXI@Z
// CDrawBase::`scalar deleting destructor', generated with the vtable. Folded
// with those of the many CDrawBase subclasses that declare no destructor.

// Address: 0x000121D0
// Status: matching
// Symbol: ??1CDrawBase@@UAE@XZ
// Implicitly declared destructor: a tail jump to CActBase::~CActBase with no
// vtable store (an empty user-declared body adds one).

// Address: 0x000121E0
// Status: matching
// The members are cleared with the memset intrinsic (lea of the range,
// then dword stores through it), not by member stores.
CPlayerBase::CPlayerBase(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) :
	CActBase(lpParent, ActID, ActFlag) {
	memset(&this->unknown0x44, 0, sizeof(CPlayerBase) - sizeof(CActBase));
}
