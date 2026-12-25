# Contributing

Issues and pull requests in Japanese or English are welcome.

**Wrong readings**: give the input, the output, the expected reading, the
dictionary file and the flags. Most come from the dictionary's costs and cannot
be fixed one by one, but they help to find patterns.

**Code**: C99 without heap, floating point or OS calls. Before a pull request:

```sh
make clean && make test && make
python3 tests/test_production.py
python3 tests/profile_test.py
python3 tests/test_numbers.py
python3 tests/run_fuzz.py
python3 tests/test_speech.py
python3 tests/test_pio_dictionary.py
python3 tests/test_usb_speaker.py
```

Changes to `src/jdict.c` must also keep the token paths of the upstream
reference (`tests/compare_tokens.py`, see [LOCAL_TESTING](docs/LOCAL_TESTING.md)).
A change that alters readings needs a measurement that shows it is better.
Do not edit `tests/reference/`. State the board and SDK with device numbers.

Contributions are accepted under the MIT license of this repository. Do not add
dictionaries, corpora or models without their source and license.
