/* The maths of Hazza Camera Fix, shared by the Linux and the Windows version. Everything is in mouse counts and milliseconds.
 *
 * Where Winds Meet moves its camera like a spring (critically damped, time constant about 29.5 ms), so the picture trails behind your hand.
 * A spring like that can be undone: send each movement harder at first, then take the surplus back. The total is always exactly what your hand did. */
#include <math.h>
#include <stdbool.h>

#define SPEED_AVERAGE_MS 3.0 /* how long the hand speed is averaged over */

/* Two leads run side by side: a strong one (FAST) for flicks and a mild one (SLOW) for careful aiming. Each movement is shared between them by how fast
 * the hand is going, and each takes back exactly its own share. Changing one lead's strength half way through overshoots badly when a flick stops dead. */
struct axis {
    double owed1[2], owed2[2]; /* still to be given back by each lead's two stages */
    double spread;             /* extra push that is still on its way out */
    double fraction;           /* part of a count that hasn't been sent yet */
};

static struct axis axes[2];
static double tau;                /* the spring to cancel, 0 while off or resting */
static double back[2] = {10, 10}; /* how fast each lead settles: fast, slow */
static double spread_ms, speed_lo, speed_hi = 1, hand_speed;

/* how much of this movement goes to the strong lead: 0 when slow, 1 when fast, smooth in between */
static double fast_share(double dt, double counts) {
    hand_speed = hand_speed * exp(-dt / SPEED_AVERAGE_MS) + fabs(counts) / SPEED_AVERAGE_MS;
    double x = fmin(1, fmax(0, (hand_speed - speed_lo) / (speed_hi - speed_lo)));
    return x * x * (3 - 2 * x);
}

/* one movement in, the movement to send out */
static double lead(struct axis *a, double in, double share, double dt) {
    double sum = 0;
    for (int m = 0; m < 2; m++) {
        double part = in * (m ? 1 - share : share), gain = tau ? tau / back[m] : 1, fade = 1 - exp(-dt / back[m]);
        double d = a->owed1[m] * fade, mid = gain * part + d;
        a->owed1[m] += (1 - gain) * part - d;
        d = a->owed2[m] * fade;
        sum += gain * mid + d;
        a->owed2[m] += (1 - gain) * mid - d;
    }
    /* the hand's own movement leaves at once, the extra push over a few ms instead of in one lump */
    double out = spread_ms > 0 ? a->spread * (1 - exp(-dt / spread_ms)) : a->spread;
    a->spread += sum - in - out;
    if (spread_ms <= 0 || !tau) { out += a->spread; a->spread = 0; }
    return in + out;
}

static int whole_counts(struct axis *a, double x) {
    x += a->fraction;
    double n = nearbyint(x);
    a->fraction = x - n;
    return (int)n;
}

static double owed(const struct axis *a) { return a->owed1[0] + a->owed1[1] + a->owed2[0] + a->owed2[1] + a->spread; }

static bool busy(void) {
    double b = 0;
    for (int i = 0; i < 2; i++)
        b += fabs(axes[i].owed1[0]) + fabs(axes[i].owed1[1]) + fabs(axes[i].owed2[0]) + fabs(axes[i].owed2[1]) + fabs(axes[i].spread);
    return b > .02;
}

/* the hand moved (in), dt ms after the last call: what to send */
static void hand_moved(const double in[2], double dt, int out[2]) {
    double share = fast_share(dt, hypot(in[0], in[1]));
    if (!busy()) dt = 0; /* nothing was owed, so the pause before this doesn't count */
    for (int i = 0; i < 2; i++) out[i] = whole_counts(&axes[i], lead(&axes[i], in[i], share, dt));
}

/* the hand is still: keep giving back what is owed */
static void hand_still(double dt, int out[2]) {
    fast_share(dt, 0);
    for (int i = 0; i < 2; i++) out[i] = whole_counts(&axes[i], lead(&axes[i], 0, 0, dt));
}

/* next to nothing is owed any more: keep the crumbs for the next movement */
static void settle(void) {
    for (int i = 0; i < 2; i++) axes[i] = (struct axis){.fraction = axes[i].fraction + owed(&axes[i])};
}
