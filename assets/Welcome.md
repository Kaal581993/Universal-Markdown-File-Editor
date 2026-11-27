# A little space for your ideas

Welcome to **Markleaf**, your lightweight native code and Markdown editor.

Write on the left. See your document take shape on the right.

## Make yourself at home

- Open a `.md` file with **Ctrl+O**, or drop it into this window.
- Save with **Ctrl+S**. Each file opens in its own tab.
- Switch between **Write**, **Split**, and **Read** in the toolbar.
- Use **Ctrl+F** to find and replace, and **Ctrl+B** for bold.
- Open a project folder with **Ctrl+Shift+O**, then browse its files on the left.
- Create a code file with **Ctrl+Shift+N** and choose an extension such as `.cpp`, `.java`, or `.tsx`.
- Press **Ctrl+Space** for local keyword and document-word completions.
- Open the embedded terminal with **Ctrl+`**. It starts only when requested.
- Pick **Solarized Dark**, **Follow system**, **Light**, or **Dark** from **View → Appearance**.

> Good notes make room for the next good idea.

## Code looks better in colour

Markdown and fenced code blocks get syntax highlighting while you write.
Name the language after the opening fence, such as `cpp`, `java`, `rust`,
`javascript`, `json`, or `bash`.

```cpp
#include <iostream>

int main() {
    const auto message = "Hello, Garuda!";
    std::cout << message << '\n';
    return 0;
}
```

## Keep things organised

| Shortcut | What it does |
| --- | --- |
| Ctrl+N | New document |
| Ctrl+O | Open Markdown files |
| Ctrl+S | Save |
| Ctrl+Shift+S | Save as |
| Ctrl+F | Find and replace |
| Ctrl+P | Print or save as PDF |
| Ctrl+Shift+E | Export to HTML |
| Ctrl+W | Close tab |

- [x] Native C++ desktop app
- [x] Live Markdown preview
- [x] Syntax highlighting
- [ ] Your next idea

Use the **Contents** panel to jump between headings. Local images and relative
Markdown links resolve from the folder containing your document.

## Ready when you are

Start a fresh document with **Ctrl+N**, or edit this one and save your own copy.

## Optional local AI

Open **Tools → Local AI assistant** to connect an existing **Ollama** or
**llama.cpp** server. List installed models, choose one, and press **Ask**.
Attaching code is optional and off by default. No model starts automatically.

Ollama defaults to two CPU threads, no GPU offload, a 2k-token context, and a
512-token reply, with an unload request after the answer. Model RAM is separate
from editor RAM. For llama.cpp, configure CPU/GPU use on its server.

Autocomplete uses local words and snippets. Semantic language-server analysis,
debugging, and a built-in model downloader are not included in this version.
