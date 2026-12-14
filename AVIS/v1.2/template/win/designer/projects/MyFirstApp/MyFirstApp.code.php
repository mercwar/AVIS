<?php
function Form_Load(AvisFormContext $ctx): void {
    $ctx->exec('MessageBoxA(' . $ctx->win->hwnd . ', "Hello", "MyFirstApp", 64)');
}

function Form_Unload(AvisFormContext $ctx): void {
}
