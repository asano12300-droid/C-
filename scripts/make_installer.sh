#!/usr/bin/env bash
set -euo pipefail

# 1. Makefile から VERSION を自動取得（環境変数 VERSION が指定されていればそちらを優先）
if [ -z "${VERSION:-}" ]; then
    if [ -f "VERSION" ]; then
        VERSION="$(tr -d '[:space:]' < VERSION)"
    elif [ -f "Makefile" ]; then
        VERSION="$(grep -E '^VERSION\s*\?=' Makefile | head -n 1 | sed -E 's/^VERSION\s*\?=\s*([^[:space:]]+).*/\1/')"
    fi
fi
if [ -z "${VERSION}" ]; then
    echo "エラー: Makefile から VERSION を取得できませんでした。"
    exit 1
fi

RELEASE_DATE="$(date +%Y-%m-%d)"
OUT_RUN="dist/ryu-lang-${VERSION}-installer.run"

# 2. binarycreator の確認
if ! command -v binarycreator >/dev/null 2>&1; then
    echo "エラー: binarycreator が見つかりません。"
    echo "Qt Installer Framework の bin ディレクトリを PATH に追加してから再実行してください。"
    echo "例: export PATH=\"\$HOME/opt/qtifw/bin:\$PATH\""
    exit 1
fi

echo "[1/11] ryuc v${VERSION} をビルド中..."
make clean
make VERSION="${VERSION}"

echo "[ 2/7] Qt IFW パッケージ構成を生成中..."
rm -rf installer/config installer/packages
mkdir -p \
    installer/config \
    installer/packages/com.ryulang.compiler/meta \
    installer/packages/com.ryulang.compiler/data \
    installer/packages/com.ryulang.editors/meta \
    installer/packages/com.ryulang.editors.vscode/meta \
    installer/packages/com.ryulang.editors.vscode/data \
    installer/packages/com.ryulang.editors.vim/meta \
    installer/packages/com.ryulang.editors.vim/data \
    installer/packages/com.ryulang.editors.nano/meta \
    installer/packages/com.ryulang.editors.nano/data \
    dist

# --- 画像設定 ---
echo "[ 3/11] ロゴ・バーナーの画像をコピー中..."
if [ -f "images/logo.png" ]; then
    cp images/logo.png installer/config/logo.png
fi

if [ - f "images/banner.png" ]; then
    cp images/banner.png installer/config/banner.png
fi


echo "[ 4/11] QtInstallerFrameworkの設定ファイル生成中..."
# --- 全体設定 (config.xml & controlscript.js) の生成
    cat <<EOF > installer/config/config.xml
<?xml version="1.0" encoding="UTF-8"?>
<Installer>
    <Name>Ryu Programming Language</Name>
    <Version>${VERSION}</Version>
    <Title>Ryu インストーラー v${VERSION}</Title>
    <Publisher>Ryu Project</Publisher>
    <StartMenuDir>Ryu</StartMenuDir>
    <TargetDir>@HomeDir@/.local/opt/ryu-lang</TargetDir>

    <!-- インストーラの画面の設定 -->
    <WizardStyle>Modern</WizardStyle>
    <WizardDefaultWidth>760</WizardDefaultWidth>
    <WizardDefaultHeight>520</WizardDefaultHeight>

    <!-- 画像とスタイルの指定 -->
    <Logo>logo.png</Logo>
    <Banner>banner.png</Banner>
    <StyleSheet>style.qss</StyleSheet>

    <AllowSpaceInPath>true</AllowSpaceInPath>
    <ControlScript>controlscript.js</ControlScript>
</Installer>
EOF
    cat <<EOF > installer/config/style.qss
/* 全体の背景とフォント */
QWidget {
    background-color: #f8fafc;
    color: #0f172a;
    font-family: "Noto Sans CJK JP", "Inter", "Segoe UI", sans-serif;
    font-size: 13px;
}

/* ボタンを角丸・フラットに */
QPushButton {
    background-color: #e2e8f0;
    color: #0f172a;
    border: none;
    border-radius: 6px;
    padding: 7px 18px;
    font-weight: 500;
}

QPushButton:hover {
    background-color: #cbd5e1;
}

QPushButton:default {
    background-color: #2563eb;
    color: #ffffff;
}

QPushButton:default:hover {
    background-color: #1d4ed8;
}

QPushButton:disabled {
    background-color: #e2e8f0;
    color: #94a3b8;
}

/* テキストエリア・ライセンス表示枠 */
QTextBrowser, QTextEdit, QPlainTextEdit, QTreeView {
    background-color: #ffffff;
    border: 1px solid #cbd5e1;
    border-radius: 6px;
    padding: 6px;
}

/* プログレスバー */
QProgressBar {
    background-color: #e2e8f0;
    border: none;
    border-radius: 5px;
    height: 10px;
    text-align: center;
}

QProgressBar::chunk {
    background-color: #2563eb;
    border-radius: 5px;
}

/* ラジオボタン・チェックボックスの余白調整 */
QRadioButton, QCheckBox {
    spacing: 8px;
}
EOF

cat <<'EOF' > installer/config/controlscript.js
function Controller() {}

Controller.prototype.TargetDirectoryPageCallback = function() {
    var targetDir = installer.value("TargetDir");

    // 既存の ~/.local/opt/ryu-lang があれば自動削除
    if (installer.fileExists(targetDir)) {
        installer.execute("rm", ["-rf", targetDir]);
    }

    // インストールフォルダ選択画面をスキップする
    gui.clickButton(buttons.NextButton);
}
EOF

echo "[ 5/11]　コンパイラの配置中..."
# --- ① コンパイラ本体（必須・ryuc のみを ~/.local/bin に配置） ---
cat <<EOF > installer/packages/com.ryulang.compiler/meta/package.xml
<?xml version="1.0" encoding="UTF-8"?>
<Package>
    <DisplayName>Ryu コンパイラ本体 (ryuc)</DisplayName>
    <Description>ryuc バイナリを ~/.local/bin にインストールします。</Description>
    <Version>${VERSION}</Version>
    <ReleaseDate>${RELEASE_DATE}</ReleaseDate>
    <Default>true</Default>
    <ForcedInstallation>true</ForcedInstallation>
    <Licenses>
        <License name="Ryu License Agreement" file="license.txt" />
    </Licenses>
    <Script>installscript.qs</Script>
</Package>
EOF

if [ -f "LICENSE" ]; then
    cp LICENSE installer/packages/com.ryulang.compiler/meta/license.txt
else
    cat << 'EOF' > installer/packages/com.ryulang.compiler/meta/license.txt
Ryu Programming Language License Agreement

Copyright (c) 2026 <asano12300-droid>

本ソフトウェアの使用にあたっては以下の条件に同意する必要があります。

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

EOF
fi
cat <<'EOF' > installer/packages/com.ryulang.compiler/meta/installscript.qs
function Component() {}

Component.prototype.createOperations = function() {
    component.createOperations();
    if (systemInfo.productType !== "windows") {
        var home = installer.value("HomeDir");
        var targetDir = installer.value("TargetDir");
        var binDir = home + "/.local/bin";
        var bashrc = home + "/.bashrc";
        var pathLine = 'export PATH="$HOME/.local/bin:$PATH"';

        // ~/.local/bin に ryuc を直接配置 (既存ファイル/リンクを消してからコピー)
        component.addOperation("Execute", "mkdir", "-p", binDir);
        component.addOperation("Execute", "rm", "-f", binDir + "/ryuc");
        component.addOperation("Execute", "cp", "-f", targetDir + "/ryuc", binDir + "/ryuc");
        component.addOperation("Execute", "chmod", "+x", binDir + "/ryuc");

        // ~/.bashrc に PATH を追加 (重複しないようにチェック)
        component.addOperation(
            "Execute",
            "bash",
            "-c",
            'touch "' + bashrc + '" && grep -qxF \'' + pathLine + '\' "' + bashrc + '" || echo \'' + pathLine + '\' >> "' + bashrc + '"'
        );
    }
}
EOF

cp build/ryuc installer/packages/com.ryulang.compiler/data/

# --- ② 親グループ: エディタ拡張 ---
echo "[ 6/11] エディターの親グループを作成中..."
cat <<EOF > installer/packages/com.ryulang.editors/meta/package.xml
<?xml version="1.0" encoding="UTF-8"?>
<Package>
    <DisplayName>エディタ拡張 (シンタックスハイライト)</DisplayName>
    <Description>各エディタ向けの .ryu ファイル色分け設定をまとめて管理します。</Description>
    <Version>${VERSION}</Version>
    <ReleaseDate>${RELEASE_DATE}</ReleaseDate>
    <Default>true</Default>
</Package>
EOF


# --- ③ VS Code 拡張機能（子・選択制） ---
echo "[ 7/11] VS Codeの拡張機能を生成中..."
if [ -d "editors/vscode" ]; then
    mkdir -p \
        installer/packages/com.ryulang.editors.vscode/meta \
        installer/packages/com.ryulang.editors.vscode/data/editors
    cat <<EOF > installer/packages/com.ryulang.editors.vscode/meta/package.xml
<?xml version="1.0" encoding="UTF-8"?>
<Package>
    <DisplayName>VS Code 拡張機能</DisplayName>
    <Description>.ryu ファイルのシンタックスハイライトを VS Code に導入します。</Description>
    <Version>${VERSION}</Version>
    <ReleaseDate>${RELEASE_DATE}</ReleaseDate>
    <Default>true</Default>
    <Script>installscript.qs</Script>
</Package>
EOF

    cat <<'EOF' > installer/packages/com.ryulang.editors.vscode/meta/installscript.qs
function Component() {}

Component.prototype.createOperations = function() {
    component.createOperations();
    if (systemInfo.productType !== "windows") {
        var home = installer.value("HomeDir");
        var targetDir = installer.value("TargetDir");
        var dst = home + "/.vscode/extensions/ryu-language";
        component.addOperation("Execute", "mkdir", "-p", home + "/.vscode/extensions");
        component.addOperation("Execute", "rm", "-rf", dst);
        component.addOperation("Execute", "cp", "-a", targetDir + "/editors/vscode", dst);
    }
}
EOF
fi

if [ -d "editors/vscode" ]; then
    mkdir -p installer/packages/com.ryulang.editors.vscode/data/editors
    cp -a editors/vscode installer/packages/com.ryulang.editors.vscode/data/editors/
fi

# --- ④ Vim / Neovim ハイライト（子・選択制） ---
echo "[ 8/11] Vim のハイライトファイルを生成中..."
cat <<EOF > installer/packages/com.ryulang.editors.vim/meta/package.xml
<?xml version="1.0" encoding="UTF-8"?>
<Package>
    <DisplayName>Vim / Neovim シンタックスハイライト</DisplayName>
    <Description>.ryu ファイルの色分け設定を ~/.vim と ~/.config/nvim に導入します。</Description>
    <Version>${VERSION}</Version>
    <ReleaseDate>${RELEASE_DATE}</ReleaseDate>
    <Default>true</Default>
    <Script>installscript.qs</Script>
</Package>
EOF

cat <<'EOF' > installer/packages/com.ryulang.editors.vim/meta/installscript.qs
function Component() {}

Component.prototype.createOperations = function() {
    component.createOperations();
    if (systemInfo.productType !== "windows") {
        var home = installer.value("HomeDir");
        var src = installer.value("TargetDir") + "/editors/vim";
        component.addOperation("Execute", "mkdir", "-p", home + "/.vim/ftdetect", home + "/.vim/syntax");
        component.addOperation("Execute", "cp", "-a", src + "/ftdetect/ryu.vim", home + "/.vim/ftdetect/");
        component.addOperation("Execute", "cp", "-a", src + "/syntax/ryu.vim", home + "/.vim/syntax/");

        component.addOperation("Execute", "mkdir", "-p", home + "/.config/nvim/ftdetect", home + "/.config/nvim/syntax");
        component.addOperation("Execute", "cp", "-a", src + "/ftdetect/ryu.vim", home + "/.config/nvim/ftdetect/");
        component.addOperation("Execute", "cp", "-a", src + "/syntax/ryu.vim", home + "/.config/nvim/syntax/");
    }
}
EOF

if [ -d "editors/vim" ]; then
    mkdir -p installer/packages/com.ryulang.editors.vim/data/editors
    cp -a editors/vim installer/packages/com.ryulang.editors.vim/data/editors/
fi

# --- ⑤ GNU nano ハイライト（子・選択制・~/.nano/ に配置） ---
echo "[ 9/11] nanoのハイライトを生成中..."
cat <<EOF > installer/packages/com.ryulang.editors.nano/meta/package.xml
<?xml version="1.0" encoding="UTF-8"?>
<Package>
    <DisplayName>GNU nano シンタックスハイライト</DisplayName>
    <Description>.ryu ファイルの色分け設定を ~/.nano/ryu.nanorc に配置し、~/.nanorc に追記します。</Description>
    <Version>${VERSION}</Version>
    <ReleaseDate>${RELEASE_DATE}</ReleaseDate>
    <Default>true</Default>
    <Script>installscript.qs</Script>
</Package>
EOF

cat <<'EOF' > installer/packages/com.ryulang.editors.nano/meta/installscript.qs
function Component() {}

Component.prototype.createOperations = function() {
    component.createOperations();
    if (systemInfo.productType !== "windows") {
        var home = installer.value("HomeDir");
        var src = installer.value("TargetDir") + "/editors/nano/ryu.nanorc";
        var dstDir = home + "/.nano";
        var nanorc = home + "/.nanorc";
        var includeLine = 'include "~/.nano/ryu.nanorc"';

        component.addOperation("Execute", "mkdir", "-p", dstDir);
        component.addOperation("Execute", "cp", "-f", src, dstDir + "/ryu.nanorc");
        component.addOperation(
            "Execute",
            "bash",
            "-c",
            'touch "' + nanorc + '" && grep -qxF \'' + includeLine + '\' "' + nanorc + '" || echo \'' + includeLine + '\' >> "' + nanorc + '"'
        );
    }
}
EOF

mkdir -p installer/packages/com.ryulang.editors.nano/data/editors/nano
if [ -f "editors/nano/ryu.nanorc" ]; then
    cp -a editors/nano/ryu.nanorc installer/packages/com.ryulang.editors.nano/data/editors/nano/
else
    cat <<'EOF' > installer/packages/com.ryulang.editors.nano/data/editors/nano/ryu.nanorc
syntax "ryu" "\.ryu$"
comment "//"

# --- キーワード別 ---
#  1. 条件分岐 &
#      (if, else)
#     制限構文  -> birightcyan
#      (for, while, try, except, finally, as, with)
#  2. 定義構文 -> red
#      (def, class)
#  3. インポート文 -> brightblack
#      (import, from)
#  4. 標準関数 -> yellow
#      (print, int, str, list, input, len, open)
#  5. 関数定義 -> brightblue
#      (def A():のA)
#  6. 数値 -> brightred
#  7. 文字列 -> brightyellow
#  8. コメント -> cyan
# ------------------

# 1
color brightcyan "\<(if|else|for|while|try|except|finally|as|return|with)\>"

# 2
color red "\<(def|class)\>"

# 3
color brightblack "\<(import|from)\>"

# 4
color yellow "\<(print|int|str|list|input|len|open)\>"

# 5
color brightblue "def[[:space:]]+[a-zA-Z_][a-zA-Z0-9_]*"

# 6
color brightred "\<[0-9]+\>"

# 7
color brightyellow "\"(\\.|[^\"])*\""

# 8
color cyan "//.*$"
EOF
fi

echo "[10/11] binarycreator で .run インストーラーを生成中..."
binarycreator --offline-only -c installer/config/config.xml -p installer/packages "${OUT_RUN}"

echo "[11/11] 完了しました！"
echo "作成されたインストーラー: ${OUT_RUN}"
