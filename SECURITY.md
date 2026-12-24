# Security

Please report memory-safety problems, such as a dictionary or text that makes
the library read or write out of bounds, through GitHub's private vulnerability
reporting for this repository rather than a public issue.

The library checks text and dictionary bounds and is fuzzed, but it does not
authenticate dictionaries. Sign or checksum them if they can be replaced.
Only the latest version receives fixes.
