/*! \file HDSPeConf.h
 *! \brief Global functions. 
 * Philippe.Bekaert@uhasselt.be - 20210907,15,16 */

#pragma once

//! \brief Make a control value change callback that runs panel method cb()
//! later, in the GUI thread. Use inside a panel (any wxEvtHandler).
//!
//! The callback is queued on the panel's own event handler, not on the
//! application: wxWidgets drops the pending calls of a window when it is
//! destroyed, so a call queued by a card event thread can never run on a
//! panel (or a card) that no longer exists. wxEvtHandler::CallAfter() is
//! safe to call from the card event threads.
#define POSTCB(cb,prop) [this](){ this->CallAfter([this](){ cb(); }); }
