# SPDX-FileCopyrightText: 2026 Core Devices LLC
# SPDX-License-Identifier: Apache-2.0

"""AppMessage and the connection interval: only messages over
APP_MESSAGE_FAST_CONNECTION_MIN_SIZE (500 bytes) ask the phone for the
fastest link; small ones, and the NACK for them, leave it relaxed."""

import struct
import time
import uuid

import pytest
from harness.errors import WatchTimeout

pytestmark = pytest.mark.integration_boards("getafix@dvt2", "obelix@pvt")

APP_MESSAGE_ENDPOINT = 0x0030
PUSH = 0x01
ACK = 0xFF
NACK = 0x7F
TUPLE_CSTRING = 1

MISSING_APP_UUID = uuid.uuid4()

FAST_MAX_INTERVAL_MS = 20  # PBL_BT_RESPONSE_TIME_MIN asks for 15 ms
FAST_MODE_TIMEOUT_S = 10  # PBL_BT_MIN_LATENCY_MODE_TIMEOUT_APP_MESSAGE_SECS
SETTLE_S = FAST_MODE_TIMEOUT_S + 3
WATCH_S = 3.0
SMALL_MESSAGES = 5
LARGE_PAYLOAD = "x" * 600  # over the 500 byte threshold


def _fast_requests(phone, since):
    """The watch's requests for the fastest link made after ``since``."""
    return [
        r
        for r in phone.link.parameter_requests[since:]
        if r.latency == 0 and r.interval_max_ms <= FAST_MAX_INTERVAL_MS
    ]


def _wait_relaxed(phone, timeout=60.0):
    """Returns once the watch has asked for the relaxed link and the fast
    mode it may have held (session setup) has expired."""
    deadline = time.monotonic() + timeout
    while not [r for r in phone.link.parameter_requests if r.latency]:
        if time.monotonic() > deadline:
            raise WatchTimeout("the watch never asked for a relaxed link")
        time.sleep(0.5)
    time.sleep(SETTLE_S)


def _push(transaction, tuples):
    body = b"".join(
        struct.pack("<IBH", key, TUPLE_CSTRING, len(v) + 1) + v.encode() + b"\0"
        for key, v in tuples
    )
    return (
        struct.pack("<BB", PUSH, transaction)
        + MISSING_APP_UUID.bytes
        + struct.pack("<B", len(tuples))
        + body
    )


def _send_push(phone, transaction, tuples, timeout=15):
    since = phone.inbox.mark()
    phone.send(APP_MESSAGE_ENDPOINT, _push(transaction, tuples))
    reply = phone.inbox.wait(
        APP_MESSAGE_ENDPOINT,
        lambda p: p[0] in (ACK, NACK) and p[1] == transaction,
        timeout,
        since,
    )
    return reply[0]


@pytest.fixture
def relaxed_phone(phone, home):
    # No built-in app accepts AppMessage anymore. A missing app still gets a system NACK.
    _wait_relaxed(phone)
    return phone


def test_small_messages_keep_link_relaxed(relaxed_phone):
    """Small messages in, and their NACKs out, never ask for the fast link."""
    since = len(relaxed_phone.link.parameter_requests)
    for n in range(SMALL_MESSAGES):
        assert _send_push(relaxed_phone, 0x40 + n, [(0, "12:34")]) == NACK
    time.sleep(WATCH_S)
    assert _fast_requests(relaxed_phone, since) == []


def test_large_message_requests_fast_link(relaxed_phone):
    """A message over the threshold still asks for the fast link, whether the
    app accepts it or not."""
    since = len(relaxed_phone.link.parameter_requests)
    assert _send_push(relaxed_phone, 0x60, [(0, LARGE_PAYLOAD)]) in (ACK, NACK)
    assert _fast_requests(relaxed_phone, since), "no request for the fast link"
