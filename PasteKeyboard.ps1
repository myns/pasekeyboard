Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

# Windows SendInput API - tam Unicode destegi
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;

public static class KeySender {
    [StructLayout(LayoutKind.Sequential)]
    public struct KEYBDINPUT {
        public ushort wVk, wScan;
        public uint dwFlags, time;
        public IntPtr dwExtraInfo;
    }
    [StructLayout(LayoutKind.Explicit, Size = 40)]
    public struct INPUT {
        [FieldOffset(0)] public uint type;
        [FieldOffset(8)] public KEYBDINPUT ki;
    }

    [DllImport("user32.dll", SetLastError = true)]
    static extern uint SendInput(uint nInputs, INPUT[] pInputs, int cbSize);

    const uint   INPUT_KEYBOARD    = 1;
    const uint   KEYEVENTF_UNICODE = 0x0004;
    const uint   KEYEVENTF_KEYUP   = 0x0002;
    const ushort VK_RETURN         = 0x0D;

    public static void TypeChar(char c) {
        if (c == '\r') return;
        var inp = new INPUT[2];
        inp[0].type = inp[1].type = INPUT_KEYBOARD;
        if (c == '\n') {
            inp[0].ki.wVk = inp[1].ki.wVk = VK_RETURN;
            inp[1].ki.dwFlags = KEYEVENTF_KEYUP;
        } else {
            inp[0].ki.wScan = inp[1].ki.wScan = (ushort)c;
            inp[0].ki.dwFlags = KEYEVENTF_UNICODE;
            inp[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        }
        SendInput(2, inp, Marshal.SizeOf(typeof(INPUT)));
    }
}
"@

# --- State ---
$global:chars      = @()
$global:charIndex  = 0
$global:countdown  = 0
$global:stopped    = $false

# --- Form ---
$form = New-Object System.Windows.Forms.Form
$form.Text = "PasteKeyboard"
$form.Size = New-Object System.Drawing.Size(520, 440)
$form.MinimumSize = New-Object System.Drawing.Size(400, 370)
$form.StartPosition = "CenterScreen"
$form.Font = New-Object System.Drawing.Font("Segoe UI", 9)

$tb = New-Object System.Windows.Forms.RichTextBox
$tb.Dock = "Top"
$tb.Height = 250
$tb.Font = New-Object System.Drawing.Font("Consolas", 10)
$tb.ScrollBars = "Vertical"
$tb.AcceptsTab = $true

# Explicit sag-tik menusu (bazi sistemlerde varsayilan calismayabiliyor)
$ctxMenu = New-Object System.Windows.Forms.ContextMenuStrip
$miCut   = $ctxMenu.Items.Add("Kes (Ctrl+X)")
$miCopy  = $ctxMenu.Items.Add("Kopyala (Ctrl+C)")
$miPaste = $ctxMenu.Items.Add("Yapistir (Ctrl+V)")
$ctxMenu.Items.Add("-") | Out-Null
$miSelAll = $ctxMenu.Items.Add("Tümünü Sec (Ctrl+A)")
$ctxMenu.Items.Add("-") | Out-Null
$miClear = $ctxMenu.Items.Add("Temizle")
$miCut.Add_Click({   $tb.Cut() })
$miCopy.Add_Click({  $tb.Copy() })
$miPaste.Add_Click({ $tb.Paste() })
$miSelAll.Add_Click({ $tb.SelectAll() })
$miClear.Add_Click({ $tb.Clear() })
$tb.ContextMenuStrip = $ctxMenu

$sep = New-Object System.Windows.Forms.Panel
$sep.Dock = "Top"; $sep.Height = 1
$sep.BackColor = [System.Drawing.SystemColors]::ControlDark

$panel = New-Object System.Windows.Forms.Panel
$panel.Dock = "Fill"
$panel.Padding = New-Object System.Windows.Forms.Padding(10, 8, 10, 8)

$statusLbl = New-Object System.Windows.Forms.Label
$statusLbl.Location = New-Object System.Drawing.Point(10, 6)
$statusLbl.Size     = New-Object System.Drawing.Size(490, 34)
$statusLbl.AutoSize = $false
$statusLbl.Text     = "Metni yapistirin. Hedef pencereyi hazirlayin. Baslat'a tiklayin ve hedef pencereye geciniz."

$delayLbl = New-Object System.Windows.Forms.Label
$delayLbl.Location  = New-Object System.Drawing.Point(10, 50)
$delayLbl.Size      = New-Object System.Drawing.Size(90, 24)
$delayLbl.Text      = "Gecikme (sn):"
$delayLbl.TextAlign = "MiddleLeft"

$delayUD = New-Object System.Windows.Forms.NumericUpDown
$delayUD.Location = New-Object System.Drawing.Point(102, 48)
$delayUD.Size     = New-Object System.Drawing.Size(58, 24)
$delayUD.Minimum  = 1; $delayUD.Maximum = 30; $delayUD.Value = 3

$speedLbl = New-Object System.Windows.Forms.Label
$speedLbl.Location  = New-Object System.Drawing.Point(172, 50)
$speedLbl.Size      = New-Object System.Drawing.Size(110, 24)
$speedLbl.Text      = "Hiz (ms/karakter):"
$speedLbl.TextAlign = "MiddleLeft"

$speedUD = New-Object System.Windows.Forms.NumericUpDown
$speedUD.Location = New-Object System.Drawing.Point(284, 48)
$speedUD.Size     = New-Object System.Drawing.Size(58, 24)
$speedUD.Minimum  = 15; $speedUD.Maximum = 2000; $speedUD.Value = 50

$charLbl = New-Object System.Windows.Forms.Label
$charLbl.Location   = New-Object System.Drawing.Point(356, 50)
$charLbl.Size       = New-Object System.Drawing.Size(134, 24)
$charLbl.Text       = "0 karakter"
$charLbl.TextAlign  = "MiddleRight"
$charLbl.ForeColor  = [System.Drawing.Color]::Gray

$startBtn = New-Object System.Windows.Forms.Button
$startBtn.Location  = New-Object System.Drawing.Point(10, 88)
$startBtn.Size      = New-Object System.Drawing.Size(100, 34)
$startBtn.Text      = "Baslat"
$startBtn.BackColor = [System.Drawing.Color]::FromArgb(0, 120, 215)
$startBtn.ForeColor = [System.Drawing.Color]::White
$startBtn.FlatStyle = "Flat"
$startBtn.FlatAppearance.BorderSize = 0

$stopBtn = New-Object System.Windows.Forms.Button
$stopBtn.Location   = New-Object System.Drawing.Point(120, 88)
$stopBtn.Size       = New-Object System.Drawing.Size(80, 34)
$stopBtn.Text       = "Durdur"
$stopBtn.BackColor  = [System.Drawing.Color]::FromArgb(196, 43, 28)
$stopBtn.ForeColor  = [System.Drawing.Color]::White
$stopBtn.FlatStyle  = "Flat"
$stopBtn.FlatAppearance.BorderSize = 0
$stopBtn.Enabled    = $false

$clearBtn = New-Object System.Windows.Forms.Button
$clearBtn.Location  = New-Object System.Drawing.Point(210, 88)
$clearBtn.Size      = New-Object System.Drawing.Size(80, 34)
$clearBtn.Text      = "Temizle"
$clearBtn.FlatStyle = "Flat"

# --- Timerlar (UI thread'ini bloklamaz) ---
$countdownTimer          = New-Object System.Windows.Forms.Timer
$countdownTimer.Interval = 1000

$typingTimer             = New-Object System.Windows.Forms.Timer

function Stop-All {
    $countdownTimer.Stop()
    $typingTimer.Stop()
    $stopBtn.Enabled  = $false
    $startBtn.Enabled = $true
    $clearBtn.Enabled = $true
}

$countdownTimer.Add_Tick({
    $global:countdown--
    if ($global:countdown -le 0) {
        $countdownTimer.Stop()
        $statusLbl.ForeColor = [System.Drawing.SystemColors]::ControlText
        $statusLbl.Text = "Yaziliyor...  0 / $($global:chars.Length)"
        $typingTimer.Start()
    } else {
        $statusLbl.Text = "Hedef pencereye gecin!  $global:countdown saniye kaldi..."
    }
})

$typingTimer.Add_Tick({
    if ($global:stopped -or $global:charIndex -ge $global:chars.Length) {
        Stop-All
        if ($global:stopped) {
            $statusLbl.ForeColor = [System.Drawing.Color]::OrangeRed
            $statusLbl.Text = "Durduruldu.  $global:charIndex / $($global:chars.Length) karakter yazildi."
        } else {
            $statusLbl.ForeColor = [System.Drawing.Color]::FromArgb(0, 140, 0)
            $statusLbl.Text = "Tamamlandi!  $($global:chars.Length) karakter yazildi."
        }
        return
    }
    [KeySender]::TypeChar($global:chars[$global:charIndex])
    $global:charIndex++
    if ($global:charIndex % 20 -eq 0) {
        $statusLbl.Text = "Yaziliyor...  $global:charIndex / $($global:chars.Length)"
    }
})

# --- Olaylar ---
$tb.Add_TextChanged({ $charLbl.Text = "$($tb.TextLength) karakter" })

$clearBtn.Add_Click({
    $tb.Clear(); $tb.Focus()
    $statusLbl.ForeColor = [System.Drawing.SystemColors]::ControlText
    $statusLbl.Text = "Metni yapistirin. Hedef pencereyi hazirlayin. Baslat'a tiklayin ve hedef pencereye geciniz."
})

$stopBtn.Add_Click({
    $global:stopped = $true
    # Tick'te yakalanacak, Stop-All orada cagrilacak
})

$startBtn.Add_Click({
    $text = $tb.Text
    if ([string]::IsNullOrEmpty($text)) {
        $statusLbl.ForeColor = [System.Drawing.Color]::Red
        $statusLbl.Text = "Hata: Metin alani bos!"
        return
    }
    $global:chars     = $text.ToCharArray()
    $global:charIndex = 0
    $global:stopped   = $false
    $global:countdown = [int]$delayUD.Value

    $typingTimer.Interval = [int]$speedUD.Value

    $startBtn.Enabled = $false
    $clearBtn.Enabled = $false
    $stopBtn.Enabled  = $true
    $statusLbl.ForeColor = [System.Drawing.SystemColors]::ControlText
    $statusLbl.Text = "Hedef pencereye gecin!  $global:countdown saniye kaldi..."
    $countdownTimer.Start()
})

$panel.Controls.AddRange(@(
    $statusLbl,
    $delayLbl, $delayUD,
    $speedLbl, $speedUD, $charLbl,
    $startBtn, $stopBtn, $clearBtn
))

$form.Controls.Add($panel)
$form.Controls.Add($sep)
$form.Controls.Add($tb)
$form.Add_Shown({ $tb.Focus() })

[void]$form.ShowDialog()
