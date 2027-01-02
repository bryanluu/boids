#include <X11/Xlib.h>
#include <X11/extensions/dpms.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include "wake.h"

static pid_t helper;

/*
    Carry on when the display wakes up.

    xfce4-screensaver 4.18 pauses us (SIGSTOP) while the display sleeps, but
    forgets to resume us when it wakes, leaving a frozen picture. We can't do
    anything while paused, so a small second process watches the display, and
    resumes us. It ends when we do. Call this before opening the display.
 */
void resumeOnWake(void)
{
    pid_t parent = getpid();
    helper = fork();
    if (helper != 0)
        return; // the parent, or it failed and we do without

    prctl(PR_SET_PDEATHSIG, SIGKILL);
    if (getppid() != parent)
        _exit(0); // it has already ended

    // the screensaver waits for our output to close, so don't hold on to it
    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);

    Display* display = XOpenDisplay(NULL);
    int event, error, asleep = 0;
    if (!display || !DPMSQueryExtension(display, &event, &error))
        _exit(0);

    while (1)
    {
        CARD16 level;
        BOOL enabled;
        if (DPMSInfo(display, &level, &enabled))
        {
            int sleeping = enabled && level != DPMSModeOn;
            if (asleep && !sleeping)
                kill(parent, SIGCONT);
            asleep = sleeping;
        }
        sleep(1);
    }
}

/*
    End the second process, before starting the program again
 */
void stopResuming(void)
{
    if (helper > 0)
    {
        kill(helper, SIGKILL);
        waitpid(helper, NULL, 0);
    }
    helper = 0;
}
