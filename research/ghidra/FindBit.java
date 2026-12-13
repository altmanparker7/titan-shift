// List BTS/BTR/BT/OR/AND instructions on [reg+disp] with a given bit number or mask.
// Usage: -postScript FindBit.java <from> <to> <disp-hex> <bit-number-dec>
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;

public class FindBit extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Address from = toAddr(args[0]), to = toAddr(args[1]);
        String disp = " + 0x" + args[2] + "]";
        int bit = Integer.parseInt(args[3]);
        String bitHex = "0x" + Integer.toHexString(bit);
        InstructionIterator it = currentProgram.getListing().getInstructions(from, true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            if (ins.getAddress().compareTo(to) >= 0) break;
            String m = ins.getMnemonicString();
            if (!(m.startsWith("BT"))) continue;
            String text = ins.toString();
            if (text.contains(disp) && text.endsWith("," + bitHex)) {
                Function f = getFunctionContaining(ins.getAddress());
                println("BIT " + ins.getAddress() + " " + (f == null ? "?" : f.getName()) + "  " + text);
            }
        }
    }
}
