# SMS forwarding for the desktop bench

**November 15, 2026.** The desktop bench needed to forward outgoing alerts to one configured phone number. We chose SMS.ru for that one-way path. Incoming messages and acknowledgments still run locally in the simulated phone window. [Desktop setup](../desktop/README.md)

## Sending and delivery status

SMS.ru accepts an HTTPS request with an `api_id` and returns a JSON result for each recipient. The desktop app uses POST and checks the result for the specified number. Status `100` means the provider accepted the message for sending. It does not confirm delivery to the handset. The `test=1` option checks the request without sending or charging. The app avoids retries when the result is uncertain because the provider might already have accepted the message. [Send API](https://sms.ru/api/send)

The provider documents a callback for the status of an outgoing message. The API material reviewed for this integration did not establish support for receiving a subscriber’s text reply through that callback. [Status callback](https://sms.ru/api/callback_add) · [API index](https://sms.ru/api)

The bench tests used mock responses. Live submission and delivery through this provider still need a test with an account, sender settings and balance. Charges depend on the route, message type and number of SMS segments.

## If two-way messaging is needed

SMSC documented two ways to receive a subscriber’s text: a shared number with a prefix or a dedicated number. Incoming messages can be fetched through its API. This was an option for a later phase. Some receiving numbers restrict traffic from internet services, so two virtual numbers exchanging messages would need a separate compatibility check. [Receiving SMS](https://smsc.ru/receive/) · [Inbox API](https://smsc.ru/api/http/get_data/inbox/)
