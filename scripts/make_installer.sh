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

echo "[1/4] ryuc v${VERSION} をビルド中..."
make clean
make VERSION="${VERSION}"

echo "[2/4] Qt IFW パッケージ構成を生成中..."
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

# --- 全体設定 (config.xml & controlscript.js) ---
cat <<EOF > installer/config/config.xml
<?xml version="1.0" encoding="UTF-8"?>
<Installer>
    <Name>Ryu Programming Language</Name>
    <Version>${VERSION}</Version>
    <Title>Ryu インストーラー v${VERSION}</Title>
    <Publisher>Ryu Project</Publisher>
    <StartMenuDir>Ryu</StartMenuDir>
    <TargetDir>@HomeDir@/.local/opt/ryu-lang</TargetDir>
    <WizardStyle>Modern</WizardStyle>
    <AllowSpaceInPath>true</AllowSpaceInPath>
    <ControlScript>controlscript.js</ControlScript>
</Installer>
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
    <Script>installscript.qs</Script>
</Package>
EOF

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

# キーワード
color cyan "\<(if|else|return|import|from|as)\>"
color green "\<(with|def|class)\>"
color yellow "\<(print|int|str|list|input|len|open)\>"
color magenta "\<(json|os)\>"

# 関数定義 (fn の後ろの名前)
color brightblue "fn[[:space:]]+[a-zA-Z_][a-zA-Z0-9_]*"

# 数値
color brightred "\<[0-9]+\>"

# 文字列
color brightyellow "\"(\\.|[^\"])*\""

# コメント
color brightblack "//.*$"
EOF
fi

echo "[3/4] binarycreator で .run インストーラーを生成中..."
binarycreator --offline-only -c installer/config/config.xml -p installer/packages "${OUT_RUN}"

echo "[4/4] 完了しました！"
echo "作成されたインストーラー: ${OUT_RUN}"
