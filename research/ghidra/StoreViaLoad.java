// Find "MOV R,[X + loadDisp]" followed (within a window of instructions, same function) by a store to [R + storeDisp].
// Usage: -postScript StoreViaLoad.java <from> <to> <loadDisp-hex> <storeDisp-hex> <window>
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import java.util.regex.*;

public class StoreViaLoad extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        Address from = toAddr(a[0]), to = toAddr(a[1]);
        String loadDisp = a[2], storeDisp = a[3];
        int window = Integer.parseInt(a[4]);
        Pattern load = Pattern.compile("^MOV (R[A-Z0-9]+),qword ptr \\[[A-Z0-9]+ \\+ 0x" + loadDisp + "\\]$");
        InstructionIterator it = currentProgram.getListing().getInstructions(from, true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            if (ins.getAddress().compareTo(to) >= 0) break;
            Matcher m = load.matcher(ins.toString());
            if (!m.matches()) continue;
            String reg = m.group(1);
            Function f = getFunctionContaining(ins.getAddress());
            Pattern store = Pattern.compile("^[A-Z0-9]+ (?:[a-z]+ ptr )?\\[" + reg + " \\+ 0x" + storeDisp + "\\],.*$");
            Pattern clobber = Pattern.compile("^MOV " + reg + ",.*$");
            Instruction n = ins.getNext();
            for (int i = 0; i < window && n != null; i++, n = n.getNext()) {
                if (getFunctionContaining(n.getAddress()) != f) break;
                String t = n.toString();
                if (store.matcher(t).matches()) {
                    println("HIT " + ins.getAddress() + " " + (f == null ? "?" : f.getName()) + "  [" + ins + "]  ->  " + n.getAddress() + " " + t);
                    break;
                }
                if (clobber.matcher(t).matches()) break;
            }
        }
    }
}
