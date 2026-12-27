#!/usr/bin/env python3
"""report-page.py REPORT REPOSITORY [clipboard|comment]: the address of a GitHub page with a saved report filled in, for sending
it from the browser. GitHub answers with an error when the address and the browser's cookies come near 8 KB, and its sign-in
page packs the address a second time: 3900 characters pass there, 4500 don't (measured in December 2026). A longer report
therefore gives its first part, up to the memory figures, and says where the rest is.
"comment": prints the report for pasting it somewhere else instead, short enough for a comment on Reddit."""
import os, re, sys, urllib.parse

LIMIT = 3400
COMMENT = 9900


def page(report, repository, name, clipboard=False):
    def field(what):
        found = re.search(rf'^\| {what} \| (.*) \|$', report, re.M)
        return found[1] if found else 'unknown'

    def address(body):
        return f'https://github.com/{repository}/issues/new?' + urllib.parse.urlencode(
            {'labels': 'report', 'title': title, 'body': body})

    kind = 'crash' if field('Crash detected') == 'yes' else 'feedback'
    title = f'[report] {field("App / command")}: {kind} on {field("Distribution")}'
    if len(address(report)) <= LIMIT: return address(report)
    rest = ('\n\n*The log is missing here. ' + ('The whole report is in your clipboard: please paste it over this text.*'
            if clipboard else f'Please drop the file {name} into this field to add it.*'))
    body = main = report.split('\n**Memory**')[0].rstrip()
    while len(address(body + rest)) > LIMIT:                          # a very long note, for example
        main = main[:-40]; body = main + ' …' + ('\n```' if main.count('```') % 2 else '')
    return address(body + rest)


def comment(report):
    """The log gives up its first lines: what happened last matters most."""
    head, start, log = report.partition('</summary>\n\n```\n'); room = COMMENT - len(head + start) - 2
    if len(report) <= COMMENT: return report
    if room < 500 or not log: return report[:COMMENT]
    return head + start + '…\n' + log[-room:].partition('\n')[2]


if __name__ == '__main__':
    with open(sys.argv[1], encoding='utf-8', errors='replace') as f: text = f.read()
    if sys.argv[3:] == ['comment']: print(comment(text), end='')
    else: print(page(text, sys.argv[2], os.path.basename(sys.argv[1]), sys.argv[3:] == ['clipboard']))
