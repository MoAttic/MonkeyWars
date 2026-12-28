/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The processes of the split screen proof: machines that take console lines, and a relay that loses datagrams. */
#ifndef TESTS_NET_PROOF_H
#define TESTS_NET_PROOF_H

#include <stdint.h>

/** World steps a second in the proof. The game runs 30, and the proof runs four times as fast. */
enum { PROOF_STEPS = 120 };

/**
 * Runs one machine until its input closes or it gets the quit command. Each line of the input goes to the console and each
 * line of the console goes to the output.
 * @param input Descriptor of the lines to run.
 * @param output Descriptor of the lines printed.
 * @return The exit code of the process.
 */
int Proof_Machine(int input, int output);

/**
 * Passes datagrams between clients and a host and drops some, until its input closes.
 * @param input Descriptor whose end stops the relay.
 * @param listener Bound UDP socket that clients send to.
 * @param host_port Port of the host on this machine.
 * @param loss_percent Datagrams dropped of a hundred, each way.
 * @return The exit code of the process.
 */
int Proof_Relay(int input, int listener, uint16_t host_port, unsigned loss_percent);

#endif
