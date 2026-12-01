/*! \file SndCard.cpp
 *! \brief ALSA sound card handle C++ wrapper.
 * 20210812,0902,06,16 - Philippe.Bekaert@uhasselt.be */

#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <atomic>
#include <cstdint>
#include <vector>
#include <cerrno>
#include <cstring>

#include <poll.h>
#include <unistd.h>
#include <sys/eventfd.h>

#include <alsa/asoundlib.h>

#include "SndCard.h"
#include "SndControl.h"

//! \brief SndCard control event handling thread.
//!
//! Waits with poll() on the card control descriptors AND on an eventfd used
//! to wake it up: stopping it is immediate (it used to wait up to 1 s per
//! card in snd_hctl_wait(), so quitting with N cards could take N seconds).
class SndCardEventThread {
public:
  SndCardEventThread(SndCard* _card)
    : card(_card)
  {
    wakefd = eventfd(0, EFD_CLOEXEC);
    if (wakefd < 0)
      throw std::runtime_error(std::string("SndCardEventThread: eventfd: ")
			       + strerror(errno));
    // Started last: every member used by main() is initialised by now.
    try {
      t = std::thread([this](){main();});
    } catch (...) {
      ::close(wakefd);   // the destructor does not run if we throw
      throw;
    }
  }

  ~SndCardEventThread()
  {
    shutdown_requested = true;
    uint64_t one = 1;
    if (::write(wakefd, &one, sizeof(one)) != (ssize_t)sizeof(one))
      std::cerr << "SndCardEventThread: cannot wake up event thread: "
		<< strerror(errno) << "\n";   // join() then waits for an event
    t.join();
    ::close(wakefd);
  }

private:
  SndCard* card { nullptr };
  int wakefd { -1 };
  std::atomic<bool> shutdown_requested {false};
  std::thread t;                     // declared last, started last

  void main(void)
  {
    try {
      snd_hctl_t* hctl = *card;
      int n = SndCheckErr(snd_hctl_poll_descriptors_count(hctl),
			  "hctl_poll_descriptors_count");
      std::vector<struct pollfd> fds(n + 1);
      int got = SndCheckErr(snd_hctl_poll_descriptors(hctl, fds.data(), n),
			    "hctl_poll_descriptors");
      if (got != n)
	throw std::runtime_error("snd_hctl_poll_descriptors returned "
				 + std::to_string(got) + " descriptors, expected "
				 + std::to_string(n));
      fds[n].fd = wakefd;
      fds[n].events = POLLIN;

      while (!shutdown_requested) {
	for (auto& f: fds) f.revents = 0;
	if (poll(fds.data(), fds.size(), -1) < 0) {
	  if (errno == EINTR)
	    continue;
	  throw std::runtime_error(std::string("poll: ") + strerror(errno));
	}
	if (fds[n].revents)
	  break;               // woken up by the destructor

	unsigned short revents = 0;
	SndCheckErr(snd_hctl_poll_descriptors_revents(hctl, fds.data(), n, &revents),
		    "hctl_poll_descriptors_revents");
	if (revents & (POLLERR | POLLHUP | POLLNVAL))
	  throw std::runtime_error("control device error (card removed or driver unloaded?)");
	if (revents & POLLIN)
	  SndCheckErr(snd_hctl_handle_events(hctl), "hctl_handle_events");
      }
    } catch (std::exception& e) {
      std::cerr << "SndCardEventThread: " << e.what() << " on card "
		<< card->getName() << ": no more status updates for this card.\n";
    } catch (...) {
      std::cerr << "SndCardEventThread: unknown error on card "
		<< card->getName() << ": no more status updates for this card.\n";
    }
  }
};

void SndCard::open(const std::string& name)
{
  try {
    // open the card.
    SndCheckErr(snd_hctl_open(&hctl, name.c_str(), SND_CTL_NONBLOCK), "hctl_open_ctl");
    ctl = snd_hctl_ctl(hctl);

    // load card info.
    SndCheckErr(snd_ctl_card_info_malloc(&card_info), "ctl_card_info_malloc");
    SndCheckErr(snd_ctl_card_info(ctl, card_info), "ctl_card_info");

    // pre-load control elements.
    SndCheckErr(snd_hctl_load(hctl), "hctl_load");
  } catch (...) {
    // The destructor does not run when the constructor throws.
    close();
    throw;
  }
}

void SndCard::close(void)
{
  stopEventThread();

  if (card_info)
    snd_ctl_card_info_free(card_info);
  card_info = nullptr;
  if (hctl)
    snd_hctl_close(hctl);
  hctl = nullptr;
  ctl = nullptr;
}

void SndCard::startEventThread(void)
{
  if (!evThread)
    evThread = new SndCardEventThread(this);
}

void SndCard::stopEventThread(void)
{
  delete evThread;
  evThread = nullptr;
}

void SndCard::ioctl(uint32_t request, int mode, void* pdata) const
{
  snd_hwdep_t *hw {nullptr};
  SndCheckErr(snd_hwdep_open(&hw, name.c_str(), mode), "hwdep_open");
  int rc = snd_hwdep_ioctl(hw, request, pdata);
  snd_hwdep_close(hw);               // also when the ioctl failed (fd leak)
  SndCheckErr(rc, "hwdep_ioctl");
}

const std::vector<class SndControl*> SndCard::getControls(void) const
{
  std::vector<SndControl*> controls;

  for (snd_hctl_elem_t* elem = snd_hctl_first_elem(hctl);
       elem; elem = snd_hctl_elem_next(elem)) {
    controls.push_back(SndControl::Create(this, elem));
  }

  return controls;
}
